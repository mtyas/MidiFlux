#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <functional>
#include <vector>
#include <algorithm>

/** Always remembers the MIDI that was last played, so a pattern can be kept after hearing it.
    The audio thread writes without locks or allocations; the window reads. */
class MidiCapture
{
public:
    /** Audio thread, once per block. ppq is the host's position in quarter notes, while it is playing */
    void record(const juce::MidiBuffer& midi, int numSamples, double sampleRate, double bpm,
                double beatsPerBar, bool isPlaying, double ppq) noexcept
    {
        if (sampleRate <= 0.0 || numSamples <= 0)
            return;
        bpm = bpm > 0.0 ? bpm : 120.0;
        beatsPerBar = beatsPerBar > 0.0 ? beatsPerBar : 4.0;

        // The clock only moves forwards. When the host starts or jumps, it skips on to the same place in the bar
        if (isPlaying && std::abs(ppq - expectedPpq) > 1.0e-3)
        {
            double skip = std::fmod(ppq - clock, beatsPerBar);
            if (skip < -1.0e-6) skip += beatsPerBar;
            clock += juce::jmax(0.0, skip);
        }

        const double beatsPerSample = bpm / 60.0 / sampleRate;
        for (const auto event : midi)
        {
            if (event.numBytes < 1 || event.numBytes > 3 || event.data[0] >= 0xf0)
                continue;
            juce::uint64 packed = static_cast<juce::uint64>(event.numBytes) << 24;
            for (int i = 0; i < event.numBytes; ++i)
                packed |= static_cast<juce::uint64>(event.data[i]) << (8 * i);

            const auto index = written.load(std::memory_order_relaxed);
            auto& slot = events[static_cast<size_t>(index % capacity)];
            slot.beat.store(clock + event.samplePosition * beatsPerSample, std::memory_order_relaxed);
            slot.message.store(packed, std::memory_order_relaxed);
            written.store(index + 1, std::memory_order_release);
        }

        clock += numSamples * beatsPerSample;
        expectedPpq = isPlaying ? ppq + numSamples * beatsPerSample : -1.0e9;
        now.store(clock, std::memory_order_relaxed);
        barLength.store(beatsPerBar, std::memory_order_relaxed);
        tempo.store(bpm, std::memory_order_relaxed);
    }

    struct Event { double beat; juce::MidiMessage message; };

    struct Clip
    {
        juce::MidiMessageSequence sequence; // time stamps in beats from the start of the clip
        double lengthInBeats = 0.0, beatsPerBar = 4.0, bpm = 120.0;
        int numNotes = 0;
    };

    /** The last whole bars that were played. After playing stops, they end with the bar of the last note */
    Clip getLastBars(int bars) const
    {
        Clip clip;
        clip.beatsPerBar = barLength.load(std::memory_order_relaxed);
        clip.bpm = tempo.load(std::memory_order_relaxed);
        clip.lengthInBeats = bars * clip.beatsPerBar;

        const auto all = getEvents();
        double lastNote = -1.0;
        for (const auto& e : all)
            if (e.message.isNoteOn())
                lastNote = juce::jmax(lastNote, e.beat);
        if (lastNote < 0.0)
            return clip;

        const double bar = clip.beatsPerBar;
        const double barsPlayed = std::floor(now.load(std::memory_order_relaxed) / bar + 1.0e-6);
        const double end = bar * juce::jmin(juce::jmax(1.0, barsPlayed), std::floor(lastNote / bar + 1.0e-6) + 1.0);
        const double start = end - clip.lengthInBeats;

        // Notes are kept in pairs: one that is still sounding at an edge is cut there
        std::array<std::array<double, 128>, 16> startedAt;
        std::array<std::array<juce::uint8, 128>, 16> velocity {};
        for (auto& channel : startedAt) channel.fill(-1.0);

        const auto endNote = [&](int channel, int note, double beat)
        {
            auto& began = startedAt[static_cast<size_t>(channel - 1)][static_cast<size_t>(note)];
            if (began >= 0.0 && beat > start + 1.0e-6 && began < end - 1.0e-6)
            {
                const double from = juce::jmax(0.0, began - start);
                const double to = juce::jmax(from + 0.01, juce::jmin(clip.lengthInBeats, beat - start));
                clip.sequence.addEvent(juce::MidiMessage::noteOn(channel, note, velocity[static_cast<size_t>(channel - 1)][static_cast<size_t>(note)]), from);
                clip.sequence.addEvent(juce::MidiMessage::noteOff(channel, note), to);
                ++clip.numNotes;
            }
            began = -1.0;
        };

        for (const auto& e : all)
        {
            const auto& m = e.message;
            if (m.isNoteOn())
            {
                endNote(m.getChannel(), m.getNoteNumber(), e.beat);
                startedAt[static_cast<size_t>(m.getChannel() - 1)][static_cast<size_t>(m.getNoteNumber())] = juce::jmax(0.0, e.beat);
                velocity[static_cast<size_t>(m.getChannel() - 1)][static_cast<size_t>(m.getNoteNumber())] = m.getVelocity();
            }
            else if (m.isNoteOff())
                endNote(m.getChannel(), m.getNoteNumber(), e.beat);
            else if (m.isAllNotesOff() || m.isAllSoundOff())
                for (int note = 0; note < 128; ++note)
                    endNote(m.getChannel(), note, e.beat);
            else if (e.beat >= start && e.beat < end)
                clip.sequence.addEvent(m, e.beat - start);
        }
        for (int channel = 1; channel <= 16; ++channel)
            for (int note = 0; note < 128; ++note)
                endNote(channel, note, end);

        clip.sequence.sort();
        clip.sequence.updateMatchedPairs();
        return clip;
    }

    static bool writeFile(const Clip& clip, const juce::File& file)
    {
        constexpr int ticks = 960;
        juce::MidiMessageSequence track;
        track.addEvent(juce::MidiMessage::tempoMetaEvent(juce::roundToInt(60000000.0 / clip.bpm)), 0.0);
        const bool quarters = std::abs(clip.beatsPerBar - std::round(clip.beatsPerBar)) < 1.0e-6;
        track.addEvent(juce::MidiMessage::timeSignatureMetaEvent(juce::roundToInt(clip.beatsPerBar * (quarters ? 1.0 : 2.0)),
                                                                 quarters ? 4 : 8), 0.0);
        for (const auto* e : clip.sequence)
            track.addEvent(e->message, std::round(e->message.getTimeStamp() * ticks));
        track.addEvent(juce::MidiMessage::endOfTrack(), std::round(clip.lengthInBeats * ticks));

        juce::MidiFile midiFile;
        midiFile.setTicksPerQuarterNote(ticks);
        midiFile.addTrack(track);
        file.deleteFile();
        juce::FileOutputStream out(file);
        return out.openedOk() && midiFile.writeTo(out);
    }

private:
    std::vector<Event> getEvents() const
    {
        const auto end = written.load(std::memory_order_acquire);
        const auto begin = end > capacity ? end - capacity : 0;
        std::vector<Event> result;
        result.reserve(static_cast<size_t>(end - begin));
        for (auto i = begin; i < end; ++i)
        {
            const auto& slot = events[static_cast<size_t>(i % capacity)];
            const auto packed = slot.message.load(std::memory_order_relaxed);
            const juce::uint8 data[3] { (juce::uint8) packed, (juce::uint8) (packed >> 8), (juce::uint8) (packed >> 16) };
            const int size = juce::jlimit(1, 3, static_cast<int>(packed >> 24));
            if (data[0] >= 0x80)
                result.push_back({ slot.beat.load(std::memory_order_relaxed), juce::MidiMessage(data, size) });
        }

        // The oldest ones may have been overwritten while they were read
        const auto after = written.load(std::memory_order_acquire);
        const auto oldestSafe = after > capacity ? after - capacity : 0;
        if (oldestSafe > begin)
            result.erase(result.begin(), result.begin() + static_cast<std::ptrdiff_t>(std::min<juce::uint64>(oldestSafe - begin, result.size())));
        return result;
    }

    struct Slot { std::atomic<double> beat { 0.0 }; std::atomic<juce::uint64> message { 0 }; };
    static constexpr juce::uint64 capacity = 16384;
    std::array<Slot, capacity> events;
    std::atomic<juce::uint64> written { 0 };
    std::atomic<double> now { 0.0 }, barLength { 4.0 }, tempo { 120.0 };
    double clock = 0.0;
    double expectedPpq = -1.0e9;
};

/** Drag it into the DAW to drop the last bars as a MIDI clip. Click it to choose how many, or to save a file */
class MidiDragTile : public juce::Component, public juce::SettableTooltipClient
{
public:
    using GetClip = std::function<MidiCapture::Clip(int bars)>;

    MidiDragTile(juce::String nameForFiles, GetClip getClipToUse)
        : fileName(std::move(nameForFiles)), getClip(std::move(getClipToUse))
    {
        setTooltip("Drag into your DAW to keep the last bars as a MIDI clip. Click for the length, or to save a file.");
        setMouseCursor(juce::MouseCursor::DraggingHandCursor);
    }

    void setColours(juce::Colour backgroundColour, juce::Colour accentColour) { background = backgroundColour; accent = accentColour; repaint(); }
    void setBars(int newBars) { bars = newBars; repaint(); }

    void paint(juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced(1.5f);
        g.setColour(isMouseOver() ? background.brighter(0.15f) : background);
        g.fillRoundedRectangle(area, 4.0f);
        g.setColour(accent.withAlpha(isMouseOver() ? 1.0f : 0.6f));
        g.drawRoundedRectangle(area, 4.0f, 1.0f);

        // A small piano roll as the picture on the handle
        auto icon = area.removeFromLeft(juce::jmin(26.0f, area.getHeight() + 2.0f)).reduced(6.0f, area.getHeight() * 0.28f);
        for (int i = 0; i < 3; ++i)
            g.fillRect(icon.getX() + icon.getWidth() * 0.25f * static_cast<float>(i), icon.getY() + icon.getHeight() * 0.36f * static_cast<float>(i),
                       icon.getWidth() * 0.45f, juce::jmax(1.5f, icon.getHeight() * 0.22f));

        g.setFont(juce::Font(juce::FontOptions(juce::jmin(12.0f, area.getHeight() * 0.6f), juce::Font::bold)));
        g.drawFittedText(message.isNotEmpty() ? message : "DRAG MIDI: " + barsText(bars).toUpperCase(),
                         area.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }

    void mouseEnter(const juce::MouseEvent&) override { repaint(); }
    void mouseExit(const juce::MouseEvent&) override { message.clear(); repaint(); }
    void mouseDown(const juce::MouseEvent& e) override { dragStarted = false; if (e.mods.isPopupMenu()) showMenu(); }

    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragStarted || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 6)
            return;
        dragStarted = true;

        const auto clip = getClip(bars);
        if (clip.numNotes == 0)
            return showMessage("NOTHING PLAYED YET");

        const auto folder = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile(fileName + " MIDI");
        folder.createDirectory();
        const auto file = folder.getNonexistentChildFile(fileName + " " + barsText(bars), ".mid", false);
        if (MidiCapture::writeFile(clip, file))
            juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (!dragStarted && !e.mods.isPopupMenu() && contains(e.getPosition()))
            showMenu();
    }

private:
    static juce::String barsText(int count) { return juce::String(count) + (count == 1 ? " bar" : " bars"); }
    void showMessage(const juce::String& text) { message = text; repaint(); }

    void showMenu()
    {
        juce::PopupMenu menu;
        for (const int count : { 1, 2, 4, 8, 16 })
            menu.addItem("Last " + barsText(count), true, count == bars, [safe = SafePointer<MidiDragTile>(this), count] { if (safe != nullptr) safe->setBars(count); });
        menu.addSeparator();
        menu.addItem("Save as MIDI file...", [safe = SafePointer<MidiDragTile>(this)] { if (safe != nullptr) safe->saveAs(); });
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
    }

    void saveAs()
    {
        const auto clip = getClip(bars);
        if (clip.numNotes == 0)
            return showMessage("NOTHING PLAYED YET");
        chooser = std::make_unique<juce::FileChooser>("Save MIDI", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                                                                       .getChildFile(fileName + " " + barsText(bars) + ".mid"), "*.mid");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                 | juce::FileBrowserComponent::warnAboutOverwriting,
                             [safe = SafePointer<MidiDragTile>(this), clip](const juce::FileChooser& fc)
                             {
                                 const auto file = fc.getResult();
                                 if (file != juce::File() && !MidiCapture::writeFile(clip, file.withFileExtension("mid")) && safe != nullptr)
                                     safe->showMessage("COULD NOT SAVE");
                             });
    }

    juce::String fileName;
    GetClip getClip;
    int bars = 4;
    bool dragStarted = false;
    juce::String message;
    juce::Colour background { 0xff161b22 }, accent { 0xff58a6ff };
    std::unique_ptr<juce::FileChooser> chooser;
};
