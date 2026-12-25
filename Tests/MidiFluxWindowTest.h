#pragma once

#include "../Source/PluginEditor.h"
#include <functional>
#include <iostream>

/** The window: every control of every module in its place, and every part of the pictures can be dragged */
inline void testMidiFluxWindow(const std::function<void(bool, const juce::String&)>& check)
{
    using namespace MidiFlux;
    const juce::ScopedJuceInitialiser_GUI gui;
    if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
    {
        std::cout << "  no display here: the window is not tested" << std::endl;
        return;
    }

    struct Song : juce::AudioPlayHead
    {
        double beat = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setBpm(120.0);
            p.setPpqPosition(beat);
            p.setTimeSignature(TimeSignature { 4, 4 });
            p.setIsPlaying(true);
            return p;
        }
    } song;

    MidiFluxAudioProcessor processor;
    processor.setPlayConfigDetails(0, 2, 48000.0, 512);
    processor.prepareToPlay(48000.0, 512);
    processor.windowWidth = 1300;
    processor.windowHeight = 860;
    auto& chain = processor.getChain();
    const auto wait = [](int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); };
    std::unique_ptr<juce::AudioProcessorEditor> window(processor.createEditorIfNeeded());
    auto* editor = dynamic_cast<MidiFluxAudioProcessorEditor*>(window.get());
    check(editor != nullptr && editor->getWidth() == 1300 && editor->getHeight() == 860, "The window opens at the size it was left");
    if (editor == nullptr)
        return;
    window->addToDesktop(0);
    window->setVisible(true);
    auto& content = editor->getContent();
    auto& rack = content.getRack();
    wait(60);

    juce::AudioBuffer<float> audio(2, 512);
    const auto play = [&](std::initializer_list<juce::MidiMessage> messages, int blocks = 1)
    {
        juce::MidiBuffer midi;
        for (const auto& m : messages) midi.addEvent(m, 0);
        for (int i = 0; i < blocks; ++i)
        {
            processor.processBlock(audio, midi);
            midi.clear();
            song.beat += 512.0 / 48000.0 * 2.0;
        }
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
    juce::String where;
    const std::function<void(juce::Component&)> look = [&](juce::Component& parent)
    {
        juce::Array<juce::Component*> controls;
        for (auto* c : parent.getChildren())
        {
            if (!c->isVisible()) continue;
            const bool control = dynamic_cast<juce::Slider*>(c) || dynamic_cast<juce::Button*>(c) || dynamic_cast<juce::ComboBox*>(c) || dynamic_cast<BlockChoice*>(c) || dynamic_cast<BlockPicture*>(c)
                              || dynamic_cast<BlockCardComponent*>(c) || dynamic_cast<ModulePalette*>(c);
            if (control)
            {
                controls.add(c);
                const auto name = where + ": " + (c->getTitle().isNotEmpty() ? c->getTitle() : c->getName());
                if (!parent.getLocalBounds().contains(c->getBounds()) || c->getWidth() < 14 || c->getHeight() < 14) { inside = false; std::cout << "  outside or tiny: " << name << " " << c->getBounds().toString() << std::endl; }
                auto* tip = dynamic_cast<juce::TooltipClient*>(c);
                if (tip != nullptr && tip->getTooltip().isEmpty() && !dynamic_cast<PresetBox*>(c) && !dynamic_cast<BlockPicture*>(c) && !dynamic_cast<ModulePalette*>(c)) { helped = false; std::cout << "  no help: " << name << std::endl; }
            }
            if (!control || dynamic_cast<BlockCardComponent*>(c))
                look(*c);
        }
        for (int i = 0; i < controls.size(); ++i)
            for (int j = 0; j < i; ++j)
                if (controls[i]->getBounds().intersects(controls[j]->getBounds())) { apart = false; std::cout << "  overlap: " << where << ": " << controls[i]->getTitle() << " / " << controls[j]->getTitle() << std::endl; }
    };

    // Racks of all sizes, in small, wide and tall windows, with all panels open and closed
    const auto& catalog = MidiBlockFactory::getCatalog();
    const juce::Point<int> sizes[] { { 1240, 800 }, { 744, 480 }, { 1700, 800 }, { 1240, 1200 } };
    for (const bool panels : { false, true })
    {
        content.showPanels(panels, panels, panels);
        for (const auto size : sizes)
        {
            editor->setSize(size.x, size.y);
            for (int count = 0; count <= 10; ++count)
            {
                chain.clearAllBlocks();
                for (int i = 0; i < count; ++i)
                    chain.addBlock(catalog[(size_t) (count * 3 + i) % catalog.size()].typeId);
                wait(25);
                for (int more = 0; more < 200 && (int) rack.getCards().size() != count; ++more) // a busy machine needs longer
                    wait(10);
                where = juce::String(count) + " modules at " + size.toString();
                check((int) rack.getCards().size() == count, where + " have their cards");
                look(content);
            }
        }
    }
    content.showPanels(false, false, true);
    editor->setSize(1240, 800);
    check(inside, "Controls stay in their place");
    check(apart, "Controls don't cover each other");
    check(helped, "Every control has a help text");

    // Each module on its own
    const auto pictures = juce::SystemStats::getEnvironmentVariable("MIDIFLUX_PICTURES", {});
    processor.setPlayHead(&song);
    for (const auto& item : catalog)
    {
        chain.clearAllBlocks();
        chain.addBlock(item.typeId);
        wait(30);
        auto& card = *rack.getCards().front();
        auto& picture = card.getPicture();
        auto& block = *card.getBlock();
        const auto& name = item.displayName;
        const auto draw = [&] { picture.createComponentSnapshot(picture.getLocalBounds()); };
        draw();
        check(!picture.getGrips().empty(), name + " has something to drag in its picture");
        for (int i = 0; i < (int) picture.getGrips().size(); ++i)
        {
            for (int p = 0; p < block.getNumParameters(); ++p)
                block.setParameterValue(p, block.getParameterDef(p).defaultValue);
            draw();
            const auto grip = picture.getGrips()[(size_t) i];
            const auto label = name + " grip " + juce::String(i);
            for (const auto* axis : { &grip.x, &grip.y })
            {
                if (axis->param < 0)
                    continue;
                const auto& def = block.getParameterDef(axis->param);
                const float before = block.getParameterValue(axis->param);
                if (grip.key >= 0)
                {
                    picture.mouseDown(event(picture, grip.at, grip.at, 1));
                    picture.mouseUp(event(picture, grip.at, grip.at, 1));
                    check(juce::roundToInt(block.getParameterValue(axis->param)) == grip.key, label + " sets " + def.name);
                    continue;
                }
                // Towards the end that is further away
                const bool up = before - def.minValue < def.maxValue - before;
                auto to = grip.at;
                if (grip.ring) to += juce::Point<float>(150.0f, 150.0f);
                else if (axis == &grip.x) to.x += (up ? 1.0f : -1.0f) * juce::jlimit(-150.0f, 150.0f, axis->atMax - axis->atMin);
                else                      to.y += (up ? 1.0f : -1.0f) * juce::jlimit(-150.0f, 150.0f, axis->atMax - axis->atMin);
                drag(picture, grip.at, to);
                const float after = block.getParameterValue(axis->param);
                check(up || grip.ring ? after > before : after < before, label + " changes " + def.name + " (" + juce::String(before) + " to " + juce::String(after) + ")");
                picture.mouseDoubleClick(event(picture, [&] { draw(); return picture.getGrips()[(size_t) i].at; }(), grip.at, 2));
                if (!grip.ring)
                    check(std::abs(block.getParameterValue(axis->param) - def.defaultValue) < 0.001f, label + " goes back with a double-click");
                if (grip.x.param >= 0 && grip.y.param >= 0)
                    for (int p = 0; p < block.getNumParameters(); ++p) block.setParameterValue(p, block.getParameterDef(p).defaultValue);
                draw();
            }
        }
        for (int p = 0; p < block.getNumParameters(); ++p)
            block.setParameterValue(p, block.getParameterDef(p).defaultValue);

        // Notes make the picture move
        play({ juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), juce::MidiMessage::noteOn(1, 64, (juce::uint8) 80), juce::MidiMessage::noteOn(1, 67, (juce::uint8) 110) }, 30);
        wait(90);
        if (pictures.isNotEmpty())
        {
            const auto file = juce::File(pictures).getChildFile(item.typeId + ".png");
            file.deleteFile();
            juce::FileOutputStream out(file);
            juce::PNGImageFormat().writeImageToStream(card.createComponentSnapshot(card.getLocalBounds(), true, 2.0f), out);
        }
        play({ juce::MidiMessage::allNotesOff(1), juce::MidiMessage::noteOff(1, 60), juce::MidiMessage::noteOff(1, 64), juce::MidiMessage::noteOff(1, 67) }, 4);
    }
    processor.setPlayHead(nullptr);

    // One drag is one step to undo, and undo keeps the card
    chain.clearAllBlocks();
    chain.addBlock("filter");
    chain.addBlock("transpose");
    wait(40);
    content.getHistory().reset(chain.getState());
    {
        auto& picture = rack.getCards().front()->getPicture();
        picture.createComponentSnapshot(picture.getLocalBounds());
        const auto grip = picture.getGrips().front();
        drag(picture, grip.at, grip.at + juce::Point<float>(60.0f, -30.0f));
        check(chain.getBlock(0)->getParameterValue(1) > 5.0f && chain.getBlock(0)->getParameterValue(3) > 5.0f, "One grip sets two controls");
        content.undo();
        wait(40);
        check(chain.getBlock(0)->getParameterValue(1) == 0.0f && !content.getHistory().canUndo(), "One undo takes the whole drag back");
        content.redo();
        wait(40);
        check(chain.getBlock(0)->getParameterValue(1) > 5.0f, "and redo brings it back");
    }

    // Moving, copying and removing
    {
        auto* second = rack.getCards()[1].get();
        second->onAction(1, BlockCardComponent::Action::MoveLeft);
        wait(40);
        check(chain.getBlock(0)->getTypeId() == "transpose" && rack.getCards().front().get() == second, "A moved module keeps its card");
        chain.getBlock(0)->setParameterValue(0, 7.0f);
        second->onAction(0, BlockCardComponent::Action::Duplicate);
        wait(40);
        check(chain.getNumBlocks() == 3 && chain.getBlock(1)->getTypeId() == "transpose" && chain.getBlock(1)->getParameterValue(0) == 7.0f, "A copy has the same settings");
        rack.getCards()[0]->onAction(0, BlockCardComponent::Action::Remove);
        wait(40);
        check(chain.getNumBlocks() == 2 && rack.getCards().size() == 2, "A module can be removed");
        rack.getPalette().onChoose("lfo");
        check(chain.getNumBlocks() == 3 && chain.getBlock(2)->getTypeId() == "lfo", "The list of modules adds one at the end");
    }

    // The keyboard plays
    {
        auto& keys = content.getKeyboard();
        chain.clearAllBlocks();
        int note = -1, velocity = 0, off = -1;
        const auto on = keys.onNoteOn;
        keys.onNoteOn = [&](int n, int v) { note = n; velocity = v; on(n, v); };
        const auto stop = keys.onNoteOff;
        keys.onNoteOff = [&](int n) { off = n; stop(n); };
        const auto at = keys.getKeyArea(61).getCentre();
        keys.mouseDown(event(keys, at, at, 1));
        keys.mouseUp(event(keys, at, at, 1));
        check(note == 61 && off == 61 && velocity > 40, "A click on a key plays it");
        note = off = -1;
        check(content.keyPressed(juce::KeyPress('d')) && note == 52, "The computer's keys play too");
        content.keyStateChanged(false);
        check(off == 52, "and let go");
        check(!content.keyPressed(juce::KeyPress('p')) && !content.keyPressed(juce::KeyPress(juce::KeyPress::spaceKey)), "Other keys are left to the DAW");
    }

    // The project keeps the window
    content.showPanels(true, false, false);
    chain.setPresetName("My own");
    juce::MemoryBlock saved;
    processor.getStateInformation(saved);
    MidiFluxAudioProcessor other;
    other.setStateInformation(saved.getData(), (int) saved.getSize());
    check(other.windowWidth == 1240 && other.windowPanels == 1 && other.getChain().getPresetName() == "My own", "A project keeps the window and the preset's name");
    window = nullptr;
}
