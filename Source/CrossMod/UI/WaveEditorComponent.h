#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../CrossModProcessor.h"

/** Draw an oscillator's wave, frame by frame, or load one from a file */
class WaveEditorComponent : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    WaveEditorComponent(CrossModProcessor& p, int oscillatorToEdit)
        : processor(p), oscillator(oscillatorToEdit), wave(p.getDrawnWave(oscillatorToEdit)),
          useAttachment(p.getAPVTS(), (oscillatorToEdit == 0 ? CrossModIDs::osc1Drawn : CrossModIDs::osc2Drawn).getParamID(), useButton)
    {
        useButton.setClickingTogglesState(true);
        for (auto* b : { &useButton, &previousButton, &nextButton, &addButton, &removeButton, &shapeButton, &smoothButton, &loadButton })
            addAndMakeVisible(b);
        addAndMakeVisible(frameLabel);
        frameLabel.setJustificationType(juce::Justification::centred);
        frameLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe5dfd2));

        previousButton.onClick = [this] { showFrame(frame - 1); };
        nextButton.onClick = [this] { showFrame(frame + 1); };
        addButton.onClick = [this]
        {
            if ((int) wave.frames.size() >= WaveFrames::maxFrames) return;
            wave.frames.insert(wave.frames.begin() + frame + 1, WaveFrames::Frame(wave.frames[(size_t) frame]));
            ++frame;
            store();
        };
        removeButton.onClick = [this]
        {
            if (wave.frames.size() < 2) return;
            wave.frames.erase(wave.frames.begin() + frame);
            frame = juce::jmin(frame, (int) wave.frames.size() - 1);
            store();
        };
        shapeButton.onClick = [this]
        {
            juce::PopupMenu menu;
            const juce::StringArray names { "Sine", "Triangle", "Saw", "Square", "Pulse", "Organ" };
            for (int i = 0; i < names.size(); ++i)
                menu.addItem(names[i], [safe = SafePointer<WaveEditorComponent>(this), i]
                {
                    if (safe == nullptr) return;
                    safe->current() = WaveFrames::makeShape(i);
                    safe->store();
                });
            menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(shapeButton));
        };
        smoothButton.onClick = [this]
        {
            const auto old = current();
            constexpr int width = 24, n = WaveFrames::size;
            for (int i = 0; i < n; ++i)
            {
                float sum = 0.0f;
                for (int k = -width; k <= width; ++k)
                    sum += old[(size_t) ((i + k + n) % n)];
                current()[(size_t) i] = sum / (float) (2 * width + 1);
            }
            store();
        };
        loadButton.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser>("Load a wave or wavetable", juce::File(), "*.wav;*.aif;*.aiff;*.flac");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [safe = SafePointer<WaveEditorComponent>(this)](const juce::FileChooser& fc)
                                 {
                                     if (safe != nullptr && fc.getResult().existsAsFile())
                                         safe->loadFile(fc.getResult());
                                 });
        };
        addButton.setTooltip("Add a frame after this one. The WAVE knob morphs through the frames.");
        removeButton.setTooltip("Remove this frame");
        loadButton.setTooltip("One cycle of up to 2048 samples, or a wavetable with 2048 samples per frame. You can also drop a file here.");

        updateLabel();
        setSize(470, 270);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff1b1d22));
        const auto area = getCanvas();
        g.setColour(juce::Colour(0xff101216));
        g.fillRoundedRectangle(area, 4.0f);
        g.setColour(juce::Colour(0xff2d323b));
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine(juce::roundToInt(area.getX() + area.getWidth() * (float) i / 8.0f), area.getY(), area.getBottom());
        g.drawHorizontalLine(juce::roundToInt(area.getCentreY()), area.getX(), area.getRight());

        const auto draw = [&](const WaveFrames::Frame& f, juce::Colour colour, float thickness)
        {
            juce::Path path;
            for (int x = 0; x <= (int) area.getWidth(); ++x)
            {
                const auto i = (size_t) juce::jmin(WaveFrames::size - 1, juce::roundToInt((float) x / area.getWidth() * (float) WaveFrames::size));
                const juce::Point<float> point(area.getX() + (float) x, area.getCentreY() - f[i] * area.getHeight() * 0.47f);
                if (x == 0) path.startNewSubPath(point); else path.lineTo(point);
            }
            g.setColour(colour);
            g.strokePath(path, juce::PathStrokeType(thickness));
        };
        const auto accent = juce::Colour(oscillator == 0 ? 0xfff39c12 : 0xff29b6f6);
        if (frame + 1 < (int) wave.frames.size())
            draw(wave.frames[(size_t) frame + 1], accent.withAlpha(0.25f), 1.0f);
        draw(wave.frames[(size_t) frame], accent, 2.0f);

        g.setColour(juce::Colour(0xff8c94a0));
        g.setFont(juce::FontOptions(10.5f));
        g.drawText(message, getLocalBounds().removeFromBottom(18).reduced(10, 0), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto top = getLocalBounds().reduced(8).removeFromTop(24);
        useButton.setBounds(top.removeFromLeft(104));
        top.removeFromLeft(10);
        previousButton.setBounds(top.removeFromLeft(24));
        frameLabel.setBounds(top.removeFromLeft(46));
        nextButton.setBounds(top.removeFromLeft(24));
        top.removeFromLeft(4);
        addButton.setBounds(top.removeFromLeft(24));
        top.removeFromLeft(2);
        removeButton.setBounds(top.removeFromLeft(24));
        top.removeFromLeft(10);
        for (auto* b : { &shapeButton, &smoothButton, &loadButton })
        {
            b->setBounds(top.removeFromLeft(58));
            top.removeFromLeft(2);
        }
    }

    void mouseDown(const juce::MouseEvent& e) override { last = {}; drawing = getCanvas().contains(e.position); draw(e.position); }
    void mouseDrag(const juce::MouseEvent& e) override { draw(e.position); }
    void mouseUp(const juce::MouseEvent&) override { if (std::exchange(drawing, false)) store(); }

    bool isInterestedInFileDrag(const juce::StringArray& files) override { return files.size() == 1 && juce::File(files[0]).hasFileExtension("wav;aif;aiff;flac"); }
    void filesDropped(const juce::StringArray& files, int, int) override { loadFile(juce::File(files[0])); }

private:
    juce::Rectangle<float> getCanvas() const { return getLocalBounds().reduced(8).withTrimmedTop(30).withTrimmedBottom(14).toFloat(); }
    WaveFrames::Frame& current() { return wave.frames[(size_t) frame]; }

    void draw(juce::Point<float> position)
    {
        if (!drawing) return;
        const auto area = getCanvas();
        const int index = juce::jlimit(0, WaveFrames::size - 1, (int) ((position.x - area.getX()) / area.getWidth() * (float) WaveFrames::size));
        const float value = juce::jlimit(-1.0f, 1.0f, (area.getCentreY() - position.y) / (area.getHeight() * 0.47f));
        const int from = last.has_value() ? last->first : index;
        const float fromValue = last.has_value() ? last->second : value;
        const int steps = juce::jmax(1, std::abs(index - from));
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / (float) steps;
            current()[(size_t) (from + (index > from ? i : index < from ? -i : 0))] = fromValue + t * (value - fromValue);
        }
        last = { index, value };
        if (!useButton.getToggleState())
            useButton.setToggleState(true, juce::sendNotificationSync);
        // Hear it while drawing, but not at every mouse move
        if (const auto now = juce::Time::getMillisecondCounter(); now - lastPreview > 60)
        {
            lastPreview = now;
            processor.previewDrawnWave(oscillator, wave);
        }
        repaint();
    }

    void store()
    {
        processor.setDrawnWave(oscillator, wave);
        updateLabel();
        repaint();
    }

    void showFrame(int index)
    {
        frame = juce::jlimit(0, (int) wave.frames.size() - 1, index);
        updateLabel();
        repaint();
    }

    void loadFile(const juce::File& file)
    {
        auto loaded = WaveFrames::fromFile(file);
        if (loaded.frames.empty())
        {
            message = "Could not read " + file.getFileName();
            repaint();
            return;
        }
        message = file.getFileName();
        wave = std::move(loaded);
        frame = 0;
        useButton.setToggleState(true, juce::sendNotificationSync);
        store();
    }

    void updateLabel() { frameLabel.setText(juce::String(frame + 1) + " / " + juce::String(wave.frames.size()), juce::dontSendNotification); }

    CrossModProcessor& processor;
    const int oscillator;
    WaveFrames wave;
    int frame = 0;
    bool drawing = false;
    std::optional<std::pair<int, float>> last;
    juce::uint32 lastPreview = 0;
    juce::String message { "Draw with the mouse. The WAVE knob morphs through the frames." };

    juce::TextButton useButton { "USE THIS WAVE" }, previousButton { "<" }, nextButton { ">" }, addButton { "+" }, removeButton { "-" },
                     shapeButton { "SHAPE" }, smoothButton { "SMOOTH" }, loadButton { "LOAD" };
    juce::Label frameLabel;
    juce::AudioProcessorValueTreeState::ButtonAttachment useAttachment;
    std::unique_ptr<juce::FileChooser> chooser;
};
