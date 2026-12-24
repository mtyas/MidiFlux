#pragma once

#include "../Source/CrossMod/CrossModProcessor.h"
#include "../Source/CrossMod/UI/CrossModEditor.h"
#include <functional>
#include <iostream>

/** The window: every control in its place, and the pictures, typed values and modulation work */
inline void testCrossModWindow(const std::function<void(bool, const char*)>& check)
{
    if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
    {
        std::cout << "  no display here: the window is not tested" << std::endl;
        return;
    }
    CrossModProcessor processor;
    processor.setPlayConfigDetails(0, 2, 48000.0, 512);
    processor.prepareToPlay(48000.0, 512);
    auto& state = processor.getAPVTS();
    const auto value = [&](const juce::ParameterID& id) { return cm::get(state, id); };
    const auto set = [&](const juce::ParameterID& id, float v) { cm::setOnce(state, id, v); };
    const auto wait = [](int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); };

    processor.editorWidth = 1500;
    std::unique_ptr<juce::AudioProcessorEditor> window(processor.createEditorIfNeeded());
    auto* editor = dynamic_cast<CrossModEditor*>(window.get());
    check(editor != nullptr && editor->getWidth() == 1500, "The window opens at the size it was left");
    if (editor == nullptr) return;
    window->addToDesktop(0);
    window->setVisible(true);
    auto& content = editor->getContent();
    wait(100);

    const std::function<juce::Component*(juce::Component&, const juce::String&)> find = [&](juce::Component& c, const juce::String& title) -> juce::Component*
    {
        for (auto* child : c.getChildren())
        {
            if (!child->isVisible()) continue;
            if (child->getTitle() == title) return child;
            if (auto* found = find(*child, title)) return found;
        }
        return nullptr;
    };
    const auto event = [](juce::Component& c, juce::Point<float> at, juce::Point<float> from, int clicks)
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, &c, &c, now, from, now, clicks, at != from);
    };
    const auto drag = [&](juce::Component& c, juce::Point<float> from, juce::Point<float> to)
    {
        c.mouseDown(event(c, from, from, 1));
        for (int i = 1; i <= 5; ++i) c.mouseDrag(event(c, from + (to - from) * ((float) i / 5.0f), from, 1));
        c.mouseUp(event(c, to, from, 1));
    };

    bool inside = true, apart = true, helped = true;
    const std::function<void(juce::Component&)> look = [&](juce::Component& parent)
    {
        juce::Array<juce::Component*> controls;
        for (auto* c : parent.getChildren())
        {
            if (!c->isVisible()) continue;
            if (dynamic_cast<juce::Slider*>(c) || dynamic_cast<juce::Button*>(c) || dynamic_cast<juce::ComboBox*>(c))
            {
                controls.add(c);
                const auto name = c->getTitle().isNotEmpty() ? c->getTitle() : c->getName();
                if (!parent.getLocalBounds().contains(c->getBounds()) || c->getBounds().isEmpty()) { inside = false; std::cout << "  outside: " << name << std::endl; }
                if (auto* tip = dynamic_cast<juce::TooltipClient*>(c); tip->getTooltip().isEmpty() && dynamic_cast<PresetBox*>(c) == nullptr) { helped = false; std::cout << "  no help: " << name << std::endl; }
            }
            else look(*c);
        }
        for (int i = 0; i < controls.size(); ++i)
            for (int j = 0; j < i; ++j)
                if (controls[i]->getBounds().intersects(controls[j]->getBounds())) { apart = false; std::cout << "  overlap: " << controls[i]->getTitle() << " / " << controls[j]->getTitle() << std::endl; }
    };
    for (int page = 0; page < 2; ++page)
        for (int order = 0; order < 4; ++order)
        {
            content.showPage(page);
            set(CrossModIDs::fxRoutingOrder, (float) order);
            wait(80);
            look(content);
        }
    set(CrossModIDs::fxRoutingOrder, 0.0f);
    check(inside, "Controls stay in their section");
    check(apart, "Controls don't cover each other");
    check(helped, "Every control has a help text");

    // Pictures
    auto* filter = find(content, "Filter curve");
    set(CrossModIDs::filterCutoff, 1000.0f);
    set(CrossModIDs::filterResonance, 0.2f);
    wait(80);
    drag(*filter, { 150.0f, 60.0f }, { 90.0f, 30.0f });
    check(value(CrossModIDs::filterCutoff) < 400.0f && value(CrossModIDs::filterResonance) > 0.3f, "Dragging the filter curve moves cutoff and resonance");
    const float low = (float) filter->getHeight() - 6.0f;
    drag(*filter, { 150.0f, low }, { 200.0f, low });
    check(value(CrossModIDs::filterEnvAmt) > 0.15f, "and its arrow the envelope amount");
    drag(*find(content, "Scope"), { 120.0f, 50.0f }, { 180.0f, 20.0f });
    check(value(CrossModIDs::crossMod1to2) > 0.04f && value(CrossModIDs::crossMod2to1) > 0.005f, "Dragging the scope sets both cross-modulations");
    const float rate = value(CrossModIDs::lfo1Rate);
    drag(*find(content, "LFO 1"), { 50.0f, 60.0f }, { 50.0f, 30.0f });
    check(value(CrossModIDs::lfo1Rate) > rate * 1.2f, "Dragging an LFO sets its rate");
    content.showPage(1);
    wait(60);

    // Modulation: drop a source on a knob
    content.showPage(0);
    auto* chip = find(content, "LFO 1") != nullptr ? find(content, "WHEEL") : nullptr;
    auto* knob = dynamic_cast<CrossModKnob*>(find(content, "RESONANCE"));
    check(chip != nullptr && knob != nullptr, "There are sources and knobs");
    if (chip != nullptr && knob != nullptr)
        drag(*chip, chip->getLocalBounds().getCentre().toFloat(), chip->getLocalPoint(knob, knob->getLocalBounds().getCentre()).toFloat());
    check(cm::Routes::to(state, ModDestination::FilterResonance).size() == 1 && cm::Routes::source(state, cm::Routes::to(state, ModDestination::FilterResonance).front()) == (int) ModSource::ModWheel,
          "Dropping a source on a knob connects them");
    processor.getUndoManager().undo();

    // What the window shows of the modulation is what the engine does
    {
        juce::AudioBuffer<float> buffer(2, 512);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::controllerEvent(1, 1, 127), 0);
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.8f), 1);
        set(CrossModIDs::modSlotSource(0), (float) ModSource::ModWheel);
        set(CrossModIDs::modSlotDest(0), (float) ModDestination::VCAPan);
        set(CrossModIDs::modSlotAmount(0), 0.5f);
        for (int i = 0; i < 40; ++i)
        {
            buffer.clear();
            processor.processBlock(buffer, midi);
            midi.clear();
        }
        check(std::abs(processor.getEngine().getShownOffset(ModDestination::VCAPan) - 0.5f) < 0.02f, "The knobs show the modulation");
        check(processor.getEngine().getShownCutoff() > 0.0f, "The filter curve shows the voice");
    }

    // The filter curve is what the filter does
    {
        float worst = 0.0f;
        juce::String where;
        for (int model = 0; model <= (int) FilterModel::Vowel; ++model)
            for (int type = 0; type < 4; ++type)
                for (const float resonance : { 0.0f, 0.5f })
                    for (const float hz : { 200.0f, 700.0f, 1300.0f, 4000.0f })
                    {
                        VintageFilter f;
                        f.setSampleRate(48000.0);
                        f.setModel((FilterModel) model);
                        f.setParameters(1000.0f, resonance, (FilterType) type, 0.0f);
                        // Correlate with the tone, so that what the saturation adds doesn't count
                        double a = 0.0, b = 0.0;
                        constexpr int length = 24000;
                        constexpr float quiet = 0.001f;
                        for (int i = 0; i < 2 * length; ++i)
                        {
                            const double w = juce::MathConstants<double>::twoPi * hz * i / 48000.0;
                            const float out = f.processSample(quiet * (float) std::sin(w));
                            if (i >= length) { a += out * std::sin(w); b += out * std::cos(w); }
                        }
                        const float real = (float) (2.0 * std::sqrt(a * a + b * b) / length / quiet);
                        const float shown = VintageFilter::getResponse((FilterModel) model, (FilterType) type, 1000.0f, resonance, 48000.0, hz);
                        const float off = std::abs(juce::Decibels::gainToDecibels(juce::jmax(real, 0.01f)) - juce::Decibels::gainToDecibels(juce::jmax(shown, 0.01f)));
                        if (off >= 1.6f) std::cout << "  model " << model << " type " << type << " res " << resonance << " " << hz << " Hz: " << real << " shown " << shown << std::endl;
                        worst = off < worst ? worst : off; // not a number counts as wrong
                    }
        check(worst < 1.6f, "The filter's picture shows what the filter does");
    }

    // Typed values, for every number in the plugin
    bool minus = true, back = true;
    for (auto* p : processor.getParameters())
        if (juce::RangedAudioParameter* f = dynamic_cast<juce::AudioParameterFloat*>(p))
            for (int i = 0; i <= 200; ++i)
            {
                const auto text = f->getText((float) i / 200.0f, 32);
                if (text.startsWith("-0 ") || text.startsWith("-0%") || text.startsWith("-0.0 ")) minus = false;
                if (f->getText(f->getValueForText(text), 32) != text) { back = false; std::cout << "  " << f->paramID << ": " << text << " -> " << f->getText(f->getValueForText(text), 32) << std::endl; break; }
            }
    check(minus, "No value reads minus zero");
    check(back, "Every value reads back as it is written");

    // What a project keeps
    processor.getPresetManager().loadPreset(2);
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    CrossModProcessor other;
    other.setStateInformation(saved.getData(), (int) saved.getSize());
    check(other.getPresetManager().getCurrentPresetName() == processor.getPresetManager().getCurrentPresetName() && other.editorWidth == 1500,
          "A project keeps the preset's name and the window's size");
    window = nullptr;
}
