#include "TransientSplitPanelComponent.h"

TransientSplitPanelComponent::TransientSplitPanelComponent(juce::AudioProcessorValueTreeState& state, TransientSplitEngine& engineToUse)
    : apvts(state), engine(engineToUse), visualizer(engineToUse)
{
    addAndMakeVisible(visualizer);

    auto setupDial = [this](juce::Slider& s, juce::Label& l, const juce::String& name, const juce::Colour& col)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 50, 14);
        s.getProperties().set("accentColor", col.toString());
        addAndMakeVisible(s);

        l.setText(name, juce::dontSendNotification);
        l.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        l.setColour(juce::Label::textColourId, TransientLookAndFeel::textMuted);
        l.setJustificationType(juce::Justification::centred);
        addAndMakeVisible(l);
    };

    const auto cyan = TransientLookAndFeel::accentTransient;
    const auto amber = TransientLookAndFeel::accentSustain;

    setupDial(attackSlider, attackLabel, "ATTACK", cyan);
    attackSlider.setTextValueSuffix(" ms");
    attackSlider.setNumDecimalPlacesToDisplay(1);

    setupDial(releaseSlider, releaseLabel, "RELEASE", amber);
    releaseSlider.setTextValueSuffix(" ms");
    releaseSlider.setNumDecimalPlacesToDisplay(1);

    setupDial(sensSlider, sensLabel, "SENSITIVITY", cyan);
    sensSlider.setNumDecimalPlacesToDisplay(2);

    setupDial(threshSlider, threshLabel, "THRESHOLD", amber);
    threshSlider.setTextValueSuffix(" dB");
    threshSlider.setNumDecimalPlacesToDisplay(1);

    setupDial(lookaheadSlider, lookaheadLabel, "LOOKAHEAD", cyan);
    lookaheadSlider.setTextValueSuffix(" ms");
    lookaheadSlider.setNumDecimalPlacesToDisplay(1);

    if (auto* mode = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(IDs::splitMode.getParamID())))
        modeCombo.addItemList(mode->choices, 1);
    addAndMakeVisible(modeCombo);

    modeLabel.setText("DETECTION", juce::dontSendNotification);
    modeLabel.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    modeLabel.setColour(juce::Label::textColourId, TransientLookAndFeel::textMuted);
    modeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(modeLabel);

    sidechainButton.getProperties().set("accentColor", juce::Colour(0xffa855f7).toString());
    sidechainButton.setTooltip("The Transient and the Dynamic splitter follow the plugin's sidechain input instead of the sound itself. "
                               "Send a track to it in your DAW");
    addAndMakeVisible(sidechainButton);
    sidechainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        apvts, IDs::splitSidechain.getParamID(), sidechainButton);

    attackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, IDs::splitAttack.getParamID(), attackSlider);
    releaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, IDs::splitRelease.getParamID(), releaseSlider);
    sensAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, IDs::splitSensitivity.getParamID(), sensSlider);
    threshAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, IDs::splitThreshold.getParamID(), threshSlider);
    lookaheadAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvts, IDs::splitLookahead.getParamID(), lookaheadSlider);
    modeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, IDs::splitMode.getParamID(), modeCombo);

    const auto setupStrip = [&](StreamStrip& strip, const juce::String& name, const juce::Colour& colour,
                                const juce::ParameterID& levelId, const juce::ParameterID& panId,
                                const juce::ParameterID& soloId, const juce::ParameterID& muteId)
    {
        strip.title.setText(name, juce::dontSendNotification);
        strip.title.setFont(juce::FontOptions(12.0f, juce::Font::bold));
        strip.title.setColour(juce::Label::textColourId, colour);
        addAndMakeVisible(strip.title);

        setupDial(strip.level, strip.levelLabel, "LEVEL", colour);
        setupDial(strip.pan, strip.panLabel, "PAN", colour);
        for (auto* button : { &strip.solo, &strip.mute })
        {
            button->setClickingTogglesState(true);
            button->getProperties().set("accentColor", (button == &strip.solo ? juce::Colour(0xffffcc00) : juce::Colour(0xffff3b30)).toString());
            addAndMakeVisible(*button);
        }

        using State = juce::AudioProcessorValueTreeState;
        strip.levelAttachment = std::make_unique<State::SliderAttachment>(apvts, levelId.getParamID(), strip.level);
        strip.panAttachment = std::make_unique<State::SliderAttachment>(apvts, panId.getParamID(), strip.pan);
        strip.soloAttachment = std::make_unique<State::ButtonAttachment>(apvts, soloId.getParamID(), strip.solo);
        strip.muteAttachment = std::make_unique<State::ButtonAttachment>(apvts, muteId.getParamID(), strip.mute);
        strip.level.setTextValueSuffix(" dB");
    };
    setupStrip(strips[0], "ATTACK STREAM", cyan, IDs::transientGain, IDs::transientPan, IDs::transientSolo, IDs::transientMute);
    setupStrip(strips[1], "BODY STREAM", amber, IDs::sustainGain, IDs::sustainPan, IDs::sustainSolo, IDs::sustainMute);
}

void TransientSplitPanelComponent::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff0d0f14));

    g.setColour(TransientLookAndFeel::textBright);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText("TRANSIENT & SUSTAIN SPECTRAL SPLITTER ENGINE", 16, 10, 450, 18, juce::Justification::left);

    g.setColour(TransientLookAndFeel::textMuted);
    g.setFont(juce::FontOptions(10.5f));
    g.drawText("High-speed envelope & ratio extraction feeds pure Attack & Sustain streams to any slot", 16, 28, 550, 16, juce::Justification::left);

    for (const auto& strip : strips)
    {
        g.setColour(juce::Colour(0xff12141a));
        g.fillRoundedRectangle(strip.bounds.toFloat(), 6.0f);
        g.setColour(juce::Colour(0xff222736));
        g.drawRoundedRectangle(strip.bounds.toFloat().reduced(0.5f), 6.0f, 1.0f);
    }
}

void TransientSplitPanelComponent::resized()
{
    auto area = getLocalBounds().reduced(14, 10);
    sidechainButton.setBounds(area.removeFromTop(38).removeFromRight(104).withHeight(24)); // Header space

    // Visualizer takes the top 44%
    visualizer.setBounds(area.removeFromTop(area.getHeight() * 0.44f).reduced(2));

    area.removeFromTop(8); // Gap

    // Attack and Body strips along the bottom
    auto stripRow = area.removeFromBottom(juce::roundToInt(area.getHeight() * 0.44f));
    area.removeFromBottom(8);
    for (auto& strip : strips)
    {
        strip.bounds = stripRow.removeFromLeft(&strip == &strips.front() ? (stripRow.getWidth() - 8) / 2 : stripRow.getWidth());
        stripRow.removeFromLeft(8);

        auto inner = strip.bounds.reduced(10, 6);
        auto side = inner.removeFromLeft(juce::jmin(130, inner.getWidth() / 3));
        strip.title.setBounds(side.removeFromTop(20));
        side.removeFromTop(4);
        strip.solo.setBounds(side.removeFromTop(26).reduced(4, 1));
        strip.mute.setBounds(side.removeFromTop(26).reduced(4, 1));

        auto levelArea = inner.removeFromLeft(inner.getWidth() / 2);
        strip.levelLabel.setBounds(levelArea.removeFromBottom(14));
        strip.level.setBounds(levelArea);
        strip.panLabel.setBounds(inner.removeFromBottom(14));
        strip.pan.setBounds(inner);
    }

    // Middle row: 5 dials + 1 combo
    const int itemW = area.getWidth() / 6;

    auto d1 = area.removeFromLeft(itemW);
    attackLabel.setBounds(d1.removeFromBottom(14));
    attackSlider.setBounds(d1);

    auto d2 = area.removeFromLeft(itemW);
    releaseLabel.setBounds(d2.removeFromBottom(14));
    releaseSlider.setBounds(d2);

    auto d3 = area.removeFromLeft(itemW);
    sensLabel.setBounds(d3.removeFromBottom(14));
    sensSlider.setBounds(d3);

    auto d4 = area.removeFromLeft(itemW);
    threshLabel.setBounds(d4.removeFromBottom(14));
    threshSlider.setBounds(d4);

    auto d5 = area.removeFromLeft(itemW);
    lookaheadLabel.setBounds(d5.removeFromBottom(14));
    lookaheadSlider.setBounds(d5);

    auto d6 = area;
    modeLabel.setBounds(d6.removeFromBottom(14));
    modeCombo.setBounds(d6.withSizeKeepingCentre(d6.getWidth() - 8, juce::jmin(26, d6.getHeight())));
}
