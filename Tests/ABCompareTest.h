#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

/** Switches between A and B with random settings, and opens the window on some of them. Returns the number of failures */
template <typename Processor>
int testABCompare(const juce::String& ignoredName = {})
{
    const juce::ScopedJuceInitialiser_GUI init;
    int failures = 0;
    const auto check = [&](bool passed, const char* what)
    {
        if (!passed)
        {
            std::cout << "  A/B: " << what << " - FAILED" << std::endl;
            ++failures;
        }
    };
    juce::Random random(5);
    const auto scramble = [&](Processor& p)
    {
        for (auto* q : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(q))
                r->setValueNotifyingHost(r->convertTo0to1(r->convertFrom0to1(random.nextFloat())));
    };
    const auto values = [](Processor& p)
    {
        std::vector<float> v;
        for (auto* q : p.getParameters())
            v.push_back(q->getValue());
        return v;
    };

    auto owned = std::make_unique<Processor>();
    auto& p = *owned;
    p.prepareToPlay(48000.0, 256);
    const auto same = [&](const std::vector<float>& a, const std::vector<float>& b)
    {
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs(a[i] - b[i]) > 0.002f && (ignoredName.isEmpty() || !p.getParameters()[(int) i]->getName(64).contains(ignoredName)))
                return false;
        return true;
    };

    auto& ab = p.getABCompare();
    scramble(p);
    const auto a = values(p);
    ab.toggle();
    check(ab.isB() && same(values(p), a), "B starts as a copy of A");
    scramble(p);
    const auto b = values(p);
    ab.toggle();
    check(!ab.isB() && same(values(p), a) && !same(a, b), "A comes back");
    ab.toggle();
    check(ab.isB() && same(values(p), b), "B comes back");
    ab.copyToOther();
    ab.toggle();
    check(same(values(p), b), "B was copied to A");

    juce::MemoryBlock project;
    p.getStateInformation(project);
    ab.toggle();
    p.setStateInformation(project.getData(), (int) project.getSize());
    check(!ab.isB(), "a project opens on A");

    for (int i = 0; i < 4; ++i)
    {
        scramble(p);
        std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditorIfNeeded());
        check(editor != nullptr && editor->getWidth() > 0, "the window opens on random settings");
        scramble(p);
        p.editorBeingDeleted(editor.get());
    }
    return failures;
}
