#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <optional>
#include <vector>

/** Talks to an MTS-ESP master (ODDSound's system for tuning every plugin in a project together) through its shared
    library, if one is installed on this computer. */
class MtsEspClient
{
public:
    explicit MtsEspClient(const juce::File& libraryFile = getDefaultLibrary())
    {
        if (!libraryFile.existsAsFile() || !library.open(libraryFile.getFullPathName()))
            return;
        registerClient = reinterpret_cast<void (*)()>(library.getFunction("MTS_RegisterClient"));
        deregisterClient = reinterpret_cast<void (*)()>(library.getFunction("MTS_DeregisterClient"));
        hasMasterFunction = reinterpret_cast<bool (*)()>(library.getFunction("MTS_HasMaster"));
        getTable = reinterpret_cast<const double* (*)()>(library.getFunction("MTS_GetTuningTable"));
        shouldFilter = reinterpret_cast<bool (*)(char, char)>(library.getFunction("MTS_ShouldFilterNote"));
        if (registerClient != nullptr && hasMasterFunction != nullptr && getTable != nullptr)
            registerClient();
        else
            getTable = nullptr;
    }

    ~MtsEspClient()
    {
        if (getTable != nullptr && deregisterClient != nullptr)
            deregisterClient();
    }

    bool hasMaster() const noexcept { return getTable != nullptr && hasMasterFunction(); }
    /** 128 frequencies in Hz */
    const double* getFrequencies() const noexcept { return getTable != nullptr ? getTable() : nullptr; }
    bool shouldSkipNote(int note) const noexcept { return shouldFilter != nullptr && shouldFilter(static_cast<char>(note), static_cast<char>(-1)); }

    static juce::File getDefaultLibrary()
    {
       #if JUCE_WINDOWS
        const auto common = juce::SystemStats::getEnvironmentVariable("CommonProgramFiles", "C:\\Program Files\\Common Files");
        return juce::File(common).getChildFile("MTS-ESP").getChildFile("LIBMTS.dll");
       #elif JUCE_MAC
        return juce::File("/Library/Application Support/MTS-ESP/libMTS.dylib");
       #else
        return juce::File("/usr/local/lib/libMTS.so");
       #endif
    }

private:
    juce::DynamicLibrary library;
    void (*registerClient)() = nullptr;
    void (*deregisterClient)() = nullptr;
    bool (*hasMasterFunction)() = nullptr;
    const double* (*getTable)() = nullptr;
    bool (*shouldFilter)(char, char) = nullptr;

    JUCE_DECLARE_NON_COPYABLE(MtsEspClient)
};

/** The pitch of each MIDI note: standard, from a Scala scale (.scl) and keyboard map (.kbm), or from MTS-ESP.
    Pitches are MIDI note numbers with a fraction, so 60.5 is a quarter tone above middle C. */
class NoteTuning
{
public:
    explicit NoteTuning(const juce::File& mtsLibrary = MtsEspClient::getDefaultLibrary()) : mts(mtsLibrary) { setStandard(); }

    // ---- Audio thread
    /** Once per block */
    void update() noexcept
    {
        const bool follow = followMts.load(std::memory_order_relaxed) && mts.hasMaster();
        const double* frequencies = follow ? mts.getFrequencies() : nullptr;
        if (frequencies != nullptr)
            for (size_t i = 0; i < 128; ++i)
            {
                const double f = frequencies[i];
                if (f != lastFrequencies[i])
                {
                    lastFrequencies[i] = f;
                    live[i] = f > 0.0 ? static_cast<float>(69.0 + 12.0 * std::log2(f / 440.0)) : static_cast<float>(i);
                }
            }
        usingMts = frequencies != nullptr;
        active = usingMts || !isStandard.load(std::memory_order_relaxed);
    }

    bool isActive() const noexcept { return active; }
    bool isMtsConnected() const noexcept { return usingMts; }

    /** Works for the notes in between too, so glides stay smooth */
    float getPitch(float note) const noexcept
    {
        if (!active)
            return note;
        if (note <= 0.0f)   return pitchOf(0) + note;
        if (note >= 127.0f) return pitchOf(127) + note - 127.0f;
        const auto i = static_cast<size_t>(note);
        const float a = pitchOf(i), fraction = note - static_cast<float>(i);
        return fraction == 0.0f ? a : a + fraction * (pitchOf(i + 1) - a);
    }

    double getFrequency(float note) const noexcept { return 440.0 * std::exp2((static_cast<double>(getPitch(note)) - 69.0) / 12.0); }

    /** False for keys that a keyboard map or MTS-ESP leaves silent */
    bool isNoteUsed(int note) const noexcept
    {
        if (note < 0 || note > 127) return false;
        return usingMts ? !mts.shouldSkipNote(note) : used[static_cast<size_t>(note)].load(std::memory_order_relaxed);
    }

    // ---- Message thread
    void setStandard()
    {
        sclText.clear(); kbmText.clear(); name = "Standard";
        rebuild();
    }

    /** Return an error message, or an empty string if it worked */
    juce::String setScale(const juce::String& scl, const juce::String& newName)
    {
        std::vector<double> cents;
        if (const auto error = parseScale(scl, cents); error.isNotEmpty())
            return error;
        sclText = scl; name = newName;
        rebuild();
        return {};
    }

    juce::String setKeyboardMap(const juce::String& kbm)
    {
        KeyboardMap map;
        if (const auto error = parseMap(kbm, map); error.isNotEmpty())
            return error;
        kbmText = kbm;
        if (sclText.isEmpty()) { sclText = getEqualScale(12); name = "Standard"; }
        rebuild();
        return {};
    }

    void setFollowsMts(bool shouldFollow) noexcept { followMts.store(shouldFollow); }
    bool followsMts() const noexcept { return followMts.load(); }
    juce::String getName() const { return name; }
    bool hasKeyboardMap() const { return kbmText.isNotEmpty(); }

    /** For the project's saved state */
    juce::String toText() const
    {
        auto* object = new juce::DynamicObject();
        object->setProperty("name", name);
        object->setProperty("scl", sclText);
        object->setProperty("kbm", kbmText);
        object->setProperty("mts", followMts.load());
        return juce::JSON::toString(juce::var(object), true);
    }

    void fromText(const juce::String& text)
    {
        setStandard();
        followMts.store(true);
        const auto saved = juce::JSON::parse(text);
        if (!saved.isObject())
            return;
        followMts.store(saved.getProperty("mts", true));
        if (const auto scl = saved["scl"].toString(); scl.isNotEmpty())
            setScale(scl, saved["name"].toString());
        if (const auto kbm = saved["kbm"].toString(); kbm.isNotEmpty())
            setKeyboardMap(kbm);
    }

    static juce::String getEqualScale(int notes)
    {
        juce::String s = "! " + juce::String(notes) + "\n" + juce::String(notes) + " equal steps per octave\n" + juce::String(notes) + "\n";
        for (int i = 1; i <= notes; ++i)
            s << juce::String(1200.0 * i / notes, 6) << "\n";
        return s;
    }

    struct BuiltIn { const char* name; const char* pitches; };
    static const std::vector<BuiltIn>& getBuiltIns()
    {
        static const std::vector<BuiltIn> scales {
            { "Just (5-limit)", "16/15 9/8 6/5 5/4 4/3 45/32 3/2 8/5 5/3 9/5 15/8 2/1" },
            { "Pythagorean", "256/243 9/8 32/27 81/64 4/3 729/512 3/2 128/81 27/16 16/9 243/128 2/1" },
            { "Quarter-comma Meantone", "76.04900 193.15686 310.26471 5/4 503.42157 579.47057 696.57843 25/16 889.73529 1006.84314 1082.89214 2/1" },
            { "Werckmeister III", "90.225 192.180 294.135 390.225 498.045 588.270 696.090 792.180 888.270 996.090 1092.180 2/1" },
            { "Kirnberger III", "90.225 193.157 294.135 386.314 498.045 590.224 696.578 792.180 889.735 996.090 1088.269 2/1" },
            { "Harmonics 16-32", "17/16 9/8 19/16 5/4 21/16 11/8 3/2 13/8 27/16 7/4 15/8 2/1" } };
        return scales;
    }

    static juce::String toScale(const BuiltIn& scale)
    {
        juce::StringArray pitches;
        pitches.addTokens(scale.pitches, " ", {});
        return juce::String(scale.name) + "\n" + juce::String(pitches.size()) + "\n" + pitches.joinIntoString("\n") + "\n";
    }

private:
    struct KeyboardMap
    {
        int first = 0, last = 127, middle = 60, reference = 69, octaveDegree = 0;
        double frequency = 440.0;
        std::vector<int> degrees; // -1 is a silent key
    };

    static juce::StringArray usefulLines(const juce::String& text, bool keepEmpty)
    {
        juce::StringArray result;
        for (const auto& line : juce::StringArray::fromLines(text))
            if (!line.startsWithChar('!') && (keepEmpty || line.trim().isNotEmpty()))
                result.add(line.trim());
        return result;
    }

    static std::optional<double> parsePitch(const juce::String& line)
    {
        const auto token = line.upToFirstOccurrenceOf(" ", false, false).upToFirstOccurrenceOf("\t", false, false);
        if (token.isEmpty() || !token.containsOnly("0123456789./-+"))
            return {};
        if (token.containsChar('.'))
            return token.getDoubleValue();
        const double top = token.upToFirstOccurrenceOf("/", false, false).getDoubleValue();
        const double bottom = token.containsChar('/') ? token.fromFirstOccurrenceOf("/", false, false).getDoubleValue() : 1.0;
        if (top <= 0.0 || bottom <= 0.0)
            return {};
        return 1200.0 * std::log2(top / bottom);
    }

    static juce::String parseScale(const juce::String& text, std::vector<double>& cents)
    {
        const auto lines = usefulLines(text, true);
        if (lines.size() < 2)
            return "This is not a Scala scale.";
        const int count = lines[1].getIntValue();
        if (count < 1 || count > 1024)
            return "The scale has no usable number of notes.";
        for (int i = 2; i < lines.size() && static_cast<int>(cents.size()) < count; ++i)
        {
            if (lines[i].isEmpty()) continue;
            const auto pitch = parsePitch(lines[i]);
            if (!pitch.has_value())
                return "This line of the scale can't be read: " + lines[i];
            cents.push_back(*pitch);
        }
        return static_cast<int>(cents.size()) == count ? juce::String() : juce::String("The scale ends too early.");
    }

    static juce::String parseMap(const juce::String& text, KeyboardMap& map)
    {
        const auto lines = usefulLines(text, false);
        if (lines.size() < 7)
            return "This is not a Scala keyboard map.";
        const int size = lines[0].getIntValue();
        map.first = lines[1].getIntValue();
        map.last = lines[2].getIntValue();
        map.middle = lines[3].getIntValue();
        map.reference = lines[4].getIntValue();
        map.frequency = lines[5].getDoubleValue();
        map.octaveDegree = lines[6].getIntValue();
        if (size < 0 || size > 1024 || map.frequency <= 0.0 || !juce::isPositiveAndBelow(map.middle, 128) || !juce::isPositiveAndBelow(map.reference, 128))
            return "The keyboard map has values out of range.";
        for (int i = 0; i < size; ++i)
        {
            const auto entry = i + 7 < lines.size() ? lines[i + 7] : juce::String("x");
            map.degrees.push_back(entry.startsWithIgnoreCase("x") ? -1 : juce::jmax(0, entry.getIntValue()));
        }
        return {};
    }

    void rebuild()
    {
        std::vector<double> cents;
        KeyboardMap map;
        const bool standard = sclText.isEmpty() || parseScale(sclText, cents).isNotEmpty();
        if (standard)
            cents = { 100, 200, 300, 400, 500, 600, 700, 800, 900, 1000, 1100, 1200 };
        if (kbmText.isNotEmpty())
            parseMap(kbmText, map);

        const int scaleSize = static_cast<int>(cents.size());
        const auto centsOfDegree = [&](int degree)
        {
            const int octave = static_cast<int>(std::floor(static_cast<double>(degree) / scaleSize));
            const int step = degree - octave * scaleSize;
            return octave * cents.back() + (step == 0 ? 0.0 : cents[static_cast<size_t>(step - 1)]);
        };
        const auto centsOfKey = [&](int key) -> std::optional<double>
        {
            const int distance = key - map.middle;
            const int size = static_cast<int>(map.degrees.size());
            if (size == 0)
                return centsOfDegree(distance);
            const int octave = static_cast<int>(std::floor(static_cast<double>(distance) / size));
            const int degree = map.degrees[static_cast<size_t>(distance - octave * size)];
            if (degree < 0)
                return {};
            return octave * centsOfDegree(map.octaveDegree > 0 ? map.octaveDegree : scaleSize) + centsOfDegree(degree);
        };

        const double referencePitch = 69.0 + 12.0 * std::log2(map.frequency / 440.0);
        const double referenceCents = centsOfKey(map.reference).value_or(0.0);
        for (int key = 0; key < 128; ++key)
        {
            const auto c = centsOfKey(key);
            const bool isUsed = c.has_value() && key >= map.first && key <= map.last;
            const double pitch = c.has_value() ? referencePitch + (*c - referenceCents) / 100.0 : static_cast<double>(key);
            table[static_cast<size_t>(key)].store(static_cast<float>(juce::jlimit(-60.0, 200.0, pitch)));
            used[static_cast<size_t>(key)].store(isUsed);
        }
        isStandard.store(standard && kbmText.isEmpty());
    }

    float pitchOf(size_t note) const noexcept { return usingMts ? live[note] : table[note].load(std::memory_order_relaxed); }

    MtsEspClient mts;
    std::atomic<bool> followMts { true }, isStandard { true };
    std::array<std::atomic<float>, 128> table;
    std::array<std::atomic<bool>, 128> used;
    std::array<float, 128> live {};              // audio thread only, like the ones below
    std::array<double, 128> lastFrequencies {};
    bool usingMts = false, active = false;

    juce::String sclText, kbmText, name;

    JUCE_DECLARE_NON_COPYABLE(NoteTuning)
};
