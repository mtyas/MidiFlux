#include "UiTools.h"

namespace MidiFlux
{

void addLearnItems(juce::PopupMenu& menu, MidiChainProcessor& chain, const juce::String& id, juce::Component& owner)
{
    auto* c = &chain;
    const juce::Component::SafePointer<juce::Component> safe(&owner);
    const auto then = [safe, c](auto&& action) { return [safe, c, action] { if (safe != nullptr) { action(c->getMidiLearnManager()); safe->repaint(); } }; };
    auto& learn = chain.getMidiLearnManager();
    if (learn.isLearningParam(id))
        menu.addItem("Cancel MIDI learn", then([](MidiLearnManager& m) { m.cancelLearning(); }));
    else
        menu.addItem("MIDI learn: move a controller", then([id](MidiLearnManager& m) { m.startLearning(id); }));
    int cc = -1, channel = 0;
    if (learn.getMappingForParam(id, cc, channel))
        menu.addItem("Forget CC " + juce::String(cc) + (channel == 0 ? "" : ", channel " + juce::String(channel)), then([id](MidiLearnManager& m) { m.removeMappingForParam(id); }));
    menu.addItem("Forget all controllers", then([](MidiLearnManager& m) { m.clearAllMappings(); }));
}

void IconButton::paintButton(juce::Graphics& g, bool over, bool down)
{
    const auto area = getLocalBounds().toFloat();
    if (framed)
        getLookAndFeel().drawButtonBackground(g, *this, {}, over, down);
    const float alpha = isEnabled() ? 1.0f : 0.35f;
    const auto colour = (getToggleState() ? (framed ? Col::background : Col::accent) : over ? Col::text : framed ? Col::text : Col::muted).withMultipliedAlpha(alpha);
    g.setColour(colour);
    const auto c = area.getCentre();
    const float s = juce::jmin(area.getWidth(), area.getHeight()) * (framed ? 0.24f : 0.28f);
    const juce::PathStrokeType stroke(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;
    switch (icon)
    {
        case Icon::Undo:
        case Icon::Redo:
        {
            // An arrow that turns back
            p.startNewSubPath(-s, -s * 0.35f);
            p.lineTo(s * 0.25f, -s * 0.35f);
            p.addCentredArc(s * 0.25f, s * 0.25f, s * 0.6f, s * 0.6f, 0.0f, 0.0f, juce::MathConstants<float>::pi, false);
            p.lineTo(-s * 0.4f, s * 0.85f);
            p.startNewSubPath(-s * 0.4f, -s * 0.95f);
            p.lineTo(-s, -s * 0.35f);
            p.lineTo(-s * 0.4f, s * 0.25f);
            p.applyTransform(juce::AffineTransform::scale(icon == Icon::Undo ? 1.0f : -1.0f, 1.0f).translated(c));
            g.strokePath(p, stroke);
            break;
        }
        case Icon::Dice:
        {
            const auto box = juce::Rectangle<float>(s * 2.3f, s * 2.3f).withCentre(c);
            g.drawRoundedRectangle(box, 2.5f, 1.4f);
            for (const auto d : { juce::Point<float>(-0.55f, -0.55f), juce::Point<float>(0.0f, 0.0f), juce::Point<float>(0.55f, 0.55f) })
                g.fillEllipse(juce::Rectangle<float>(2.6f, 2.6f).withCentre(c + d * s));
            break;
        }
        case Icon::Close:
            g.drawLine({ c.translated(-s * 0.8f, -s * 0.8f), c.translated(s * 0.8f, s * 0.8f) }, 1.6f);
            g.drawLine({ c.translated(-s * 0.8f, s * 0.8f), c.translated(s * 0.8f, -s * 0.8f) }, 1.6f);
            break;
        case Icon::More:
            for (const float x : { -1.0f, 0.0f, 1.0f })
                g.fillEllipse(juce::Rectangle<float>(2.8f, 2.8f).withCentre(c.translated(x * s, 0.0f)));
            break;
        case Icon::Left:
        case Icon::Right:
        {
            const float d = icon == Icon::Left ? 1.0f : -1.0f;
            p.startNewSubPath(c.translated(s * 0.4f * d, -s * 0.9f));
            p.lineTo(c.translated(-s * 0.5f * d, 0.0f));
            p.lineTo(c.translated(s * 0.4f * d, s * 0.9f));
            g.strokePath(p, stroke);
            break;
        }
        case Icon::Loop:
            p.addCentredArc(c.x, c.y, s, s, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.3f, true);
            g.strokePath(p, stroke);
            p.clear();
            p.addTriangle(-3.0f, 0.0f, 3.0f, 0.0f, 0.0f, 4.0f);
            g.fillPath(p, juce::AffineTransform::rotation(-1.9f).translated(c.translated(-s * 0.30f, -s * 0.95f)));
            break;
    }
}

} // namespace MidiFlux
