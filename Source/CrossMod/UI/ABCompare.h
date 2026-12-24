#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

/** Two versions of the sound to switch between. Shared by mtyas plugins.

    Each side is the plugin's whole saved state, so everything that belongs to the sound comes along. What belongs to
    the player's setup (the MIDI map) stays as it is: name its XML elements in keepElements. Not saved with the project. */
class ABCompare
{
public:
    ABCompare(juce::AudioProcessor& p, juce::StringArray keepElements) : processor(p), keep(std::move(keepElements)) {}

    bool isB() const noexcept { return showsB.load(std::memory_order_relaxed); }

    /** The other side starts as a copy of this one. Message thread */
    void toggle()
    {
        juce::MemoryBlock next, now;
        processor.getStateInformation(now);
        {
            const juce::ScopedLock sl(lock);
            other.swapWith(now); // 'now' holds what the other side was
            next = now;
            showsB = !isB();
        }
        if (next.isEmpty())
            return;

        if (auto target = juce::AudioProcessor::getXmlFromBinary(next.getData(), (int) next.getSize()))
        {
            juce::MemoryBlock current;
            {
                const juce::ScopedLock sl(lock);
                current = other;
            }
            if (const auto source = juce::AudioProcessor::getXmlFromBinary(current.getData(), (int) current.getSize()))
                for (const auto& name : keep)
                {
                    target->deleteAllChildElementsWithTagName(name);
                    for (const auto* e : source->getChildWithTagNameIterator(name))
                        target->addChildElement(new juce::XmlElement(*e));
                }
            next.reset();
            juce::AudioProcessor::copyXmlToBinary(*target, next);
        }
        switchingThread = juce::Thread::getCurrentThreadId();
        processor.setStateInformation(next.getData(), (int) next.getSize());
        switchingThread = nullptr;
    }

    /** Makes the hidden side the same as the one that is heard */
    void copyToOther()
    {
        juce::MemoryBlock now;
        processor.getStateInformation(now);
        const juce::ScopedLock sl(lock);
        other = now;
    }

    /** For setStateInformation: the other side belonged to the project that was open before */
    void projectLoaded()
    {
        if (switchingThread.load() == juce::Thread::getCurrentThreadId())
            return; // it is toggle() that loads
        const juce::ScopedLock sl(lock);
        other.reset();
        showsB = false;
    }

private:
    juce::AudioProcessor& processor;
    const juce::StringArray keep;
    juce::CriticalSection lock;
    juce::MemoryBlock other;
    std::atomic<bool> showsB { false };
    std::atomic<juce::Thread::ThreadID> switchingThread { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ABCompare)
};

/** Click: the other version. Right-click: copy this version to the other */
class ABButton : public juce::TextButton, private juce::Timer
{
public:
    explicit ABButton(ABCompare& c) : compare(c)
    {
        setTitle("Compare A and B");
        setTooltip("Compare two versions of the sound: click to switch between A and B.\nRight-click to copy this version to the other. The Undo steps start again after a switch");
        startTimerHz(5);
    }

    void clicked(const juce::ModifierKeys& mods) override
    {
        if (!mods.isPopupMenu())
        {
            compare.toggle();
            repaint();
            return;
        }
        juce::PopupMenu menu;
        menu.addItem(compare.isB() ? "Copy B to A" : "Copy A to B", [safe = juce::Component::SafePointer<ABButton>(this)]
        {
            if (safe != nullptr)
                safe->compare.copyToOther();
        });
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this));
    }

    void paintButton(juce::Graphics& g, bool over, bool down) override
    {
        getLookAndFeel().drawButtonBackground(g, *this, findColour(buttonColourId), over, down);
        const auto text = findColour(textColourOffId);
        const auto area = getLocalBounds().toFloat();
        const auto half = area.getWidth() * 0.5f, inset = juce::jmin(4.0f, half * 0.2f);
        g.setFont(juce::Font(juce::FontOptions(juce::jmin(14.0f, area.getHeight() * 0.55f), juce::Font::bold)));
        for (const bool b : { false, true })
        {
            g.setColour(text.withMultipliedAlpha(compare.isB() == b ? 1.0f : 0.35f));
            g.drawText(b ? "B" : "A", b ? area.withTrimmedLeft(half).withTrimmedRight(inset) : area.withTrimmedRight(half).withTrimmedLeft(inset), juce::Justification::centred);
        }
    }

private:
    void timerCallback() override
    {
        if (shown != compare.isB())
        {
            shown = compare.isB();
            repaint();
        }
    }

    ABCompare& compare;
    bool shown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ABButton)
};
