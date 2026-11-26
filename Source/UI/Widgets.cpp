#include "Widgets.h"

#include <atomic>

namespace mkdub::ui
{

namespace
{
    juce::RangedAudioParameter* rangedFor (juce::AudioProcessorValueTreeState& state, Param p)
    {
        return dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (paramInfo (p).id));
    }

    juce::String upper (const juce::String& text)
    {
        return text.toUpperCase();
    }
} // namespace

// ---------------------------------------------------------------------------
// DubKnob
// ---------------------------------------------------------------------------

DubKnob::DubKnob (juce::AudioProcessorValueTreeState& state, Param p, const juce::String& label)
    : param (p),
      labelText (label.isNotEmpty() ? label : juce::String (paramInfo (p).name))
{
    const auto& info = paramInfo (p);

    if (auto* rp = rangedFor (state, p))
    {
        const auto range = rp->getNormalisableRange();
        setRange (range.start, range.end, range.interval);
        setSkewFactor (range.skew, range.symmetricSkew);
    }
    else
    {
        setRange (info.minValue, info.maxValue, info.interval());
    }

    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                         juce::MathConstants<float>::pi * 2.75f, true);
    setMouseDragSensitivity (170);
    setDoubleClickReturnValue (true, info.defaultValue);
    setScrollWheelEnabled (true);
    setWantsKeyboardFocus (false);
    setTooltip (juce::String (info.name));

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, info.id, *this);

    valueSource = state.getRawParameterValue (info.id);
}

void DubKnob::refreshFromParameter()
{
    if (valueSource == nullptr || isMouseButtonDown() || isMouseOverOrDragging())
        return;

    const float target = valueSource->load();

    if (std::abs ((float) getValue() - target) > 1.0e-4f)
    {
        setValue (target, juce::dontSendNotification);
        repaint();
    }
}

void DubKnob::mouseEnter (const juce::MouseEvent&)
{
    hovering = true;
    repaint();
}

void DubKnob::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
    repaint();
}

void DubKnob::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto labelArea = bounds.removeFromTop (13.0f);
    auto valueArea = bounds.removeFromBottom (14.0f);

    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float radius = diameter * 0.5f;

    const float startAngle = juce::MathConstants<float>::pi * 1.25f;
    const float sweep = juce::MathConstants<float>::pi * 1.5f;

    const auto& range = getNormalisableRange();
    const float t = juce::jlimit (0.0f, 1.0f, (float) range.convertTo0to1 (getValue()));
    const float angle = startAngle + sweep * t;

    auto pointOn = [centre, radius] (float a, float scale)
    {
        return juce::Point<float> (centre.x + radius * scale * std::sin (a),
                                   centre.y - radius * scale * std::cos (a));
    };

    // Tick marks around the arc.
    g.setColour (Palette::textFaint.withAlpha (0.55f));

    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + sweep * (float) i / 10.0f;
        const auto p1 = pointOn (a, 0.965f);
        const auto p2 = pointOn (a, i % 5 == 0 ? 1.0f : 0.985f);
        g.drawLine ({ p1, p2 }, i % 5 == 0 ? 1.3f : 0.8f);
    }

    // Arc track.
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius * 0.90f, radius * 0.90f, 0.0f,
                         startAngle, startAngle + sweep, true);
    g.setColour (juce::Colour (0xff0b0a09));
    g.strokePath (track, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    // Value arc with a soft glow.
    if (t > 0.0015f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius * 0.90f, radius * 0.90f, 0.0f,
                             startAngle, angle, true);

        g.setColour (accent.withAlpha (0.16f));
        g.strokePath (value, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        g.setColour (accent);
        g.strokePath (value, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }

    // Knob body.
    const float bodyRadius = radius * 0.70f;
    juce::ColourGradient body (juce::Colour (0xff3a3530), centre.x - bodyRadius * 0.4f,
                               centre.y - bodyRadius * 0.6f,
                               juce::Colour (0xff0d0c0b), centre.x + bodyRadius * 0.3f,
                               centre.y + bodyRadius * 0.8f, true);
    body.addColour (0.55, juce::Colour (0xff232019));
    g.setGradientFill (body);
    g.fillEllipse (juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre));

    // Brass rim.
    g.setColour (Palette::brassDark.withAlpha (hovering ? 0.95f : 0.7f));
    g.drawEllipse (juce::Rectangle<float> (bodyRadius * 2.0f, bodyRadius * 2.0f).withCentre (centre),
                   hovering ? 1.8f : 1.2f);

    // Knurled inner ring.
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    const float innerRadius = bodyRadius * 0.80f;
    g.drawEllipse (juce::Rectangle<float> (innerRadius * 2.0f, innerRadius * 2.0f).withCentre (centre), 0.8f);

    // Pointer.
    const auto tip = pointOn (angle, 0.66f);
    const auto basePt = pointOn (angle, 0.20f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine ({ basePt.translated (0.8f, 0.8f), tip.translated (0.8f, 0.8f) }, 3.4f);
    g.setColour (accent.brighter (0.25f));
    g.drawLine ({ basePt, tip }, 2.4f);

    // Centre cap.
    g.setColour (juce::Colour (0xff141210));
    g.fillEllipse (juce::Rectangle<float> (radius * 0.20f, radius * 0.20f).withCentre (centre));

    // Label and value.
    g.setColour (hovering ? Palette::amberHot : Palette::textDim);
    g.setFont (labelFont (9.6f));
    g.drawText (upper (labelText), labelArea, juce::Justification::centred, false);

    g.setColour (isMouseButtonDown() ? accent : Palette::text.withAlpha (0.92f));
    g.setFont (valueFont (10.6f));
    g.drawText (juce::String (mkdub::formatParamValue (param, (float) getValue())), valueArea,
                juce::Justification::centred, false);
}

void DubKnob::mouseDown (const juce::MouseEvent& e)
{
    if ((e.mods.isPopupMenu() || e.mods.isShiftDown()) && midiLearnHooks.learn)
    {
        juce::PopupMenu menu;
        menu.addSectionHeader (paramInfo (param).name);

        const int mapped = midiLearnHooks.query ? midiLearnHooks.query ((int) param) : -1;

        menu.addItem (1, mapped >= 0 ? "Re-learn MIDI CC (CC " + juce::String (mapped) + ")"
                                     : juce::String ("MIDI Learn"));

        if (mapped >= 0)
            menu.addItem (2, "Clear MIDI Mapping");

        const int paramIndex = (int) param;

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                            [paramIndex] (int result)
                            {
                                if (result == 1 && midiLearnHooks.learn)
                                    midiLearnHooks.learn (paramIndex);
                                else if (result == 2 && midiLearnHooks.clear)
                                    midiLearnHooks.clear (paramIndex);
                            });
        return;
    }

    juce::Slider::mouseDown (e);
}

// ---------------------------------------------------------------------------
// DubChoice
// ---------------------------------------------------------------------------

DubChoice::DubChoice (juce::AudioProcessorValueTreeState& state, Param p, const juce::String& label)
    : param (p),
      labelText (label.isNotEmpty() ? label : juce::String (paramInfo (p).name))
{
    if (auto* rp = rangedFor (state, p))
    {
        attachment = std::make_unique<juce::ParameterAttachment> (
            *rp, [this] (float v) { currentValue = v; repaint(); });
        attachment->sendInitialUpdate();
    }

    valueSource = state.getRawParameterValue (paramInfo (p).id);

    setTooltip (juce::String (paramInfo (p).name));
}

void DubChoice::refreshFromParameter()
{
    if (valueSource == nullptr)
        return;

    const float target = valueSource->load();

    if (std::abs (currentValue - target) > 1.0e-4f)
    {
        currentValue = target;
        repaint();
    }
}

void DubChoice::mouseEnter (const juce::MouseEvent&)
{
    hovering = true;
    repaint();
}

void DubChoice::mouseExit (const juce::MouseEvent&)
{
    hovering = false;
    repaint();
}

void DubChoice::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto labelArea = bounds.removeFromTop (12.0f);
    auto box = bounds.reduced (1.0f, 0.0f);

    g.setColour (hovering ? Palette::amberHot : Palette::textDim);
    g.setFont (labelFont (9.4f));
    g.drawText (upper (labelText), labelArea, juce::Justification::centredLeft, false);

    g.setColour (juce::Colour (0xff0b0a09));
    g.fillRoundedRectangle (box, 4.0f);

    g.setColour (hovering ? accent.withAlpha (0.75f) : Palette::edge);
    g.drawRoundedRectangle (box.reduced (0.5f), 4.0f, 1.0f);

    const int index = currentOption (param, currentValue);
    const char* name = optionName (param, index);

    g.setColour (accent);
    g.setFont (labelFont (11.0f));
    g.drawText (name != nullptr ? juce::String (name) : juce::String ("-"),
                box.reduced (7.0f, 0.0f).withTrimmedRight (10.0f),
                juce::Justification::centredLeft, false);

    // Chevron.
    const float cx = box.getRight() - 9.0f;
    const float cy = box.getCentreY();
    juce::Path chevron;
    chevron.startNewSubPath (cx - 3.5f, cy - 1.8f);
    chevron.lineTo (cx, cy + 2.0f);
    chevron.lineTo (cx + 3.5f, cy - 1.8f);
    g.setColour (Palette::textDim);
    g.strokePath (chevron, juce::PathStrokeType (1.4f));
}

void DubChoice::mouseDown (const juce::MouseEvent&)
{
    const int count = numOptions (param);

    if (count <= 0)
        return;

    juce::PopupMenu menu;
    const int current = currentOption (param, currentValue);

    for (int i = 0; i < count; ++i)
        menu.addItem (i + 1, optionName (param, i), true, i == current);

    menu.setLookAndFeel (&getLookAndFeel());

    auto safe = juce::Component::SafePointer<DubChoice> (this);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result <= 0)
                                return;

                            if (safe->attachment != nullptr)
                                safe->attachment->setValueAsCompleteGesture ((float) (result - 1));
                        });
}

// ---------------------------------------------------------------------------
// LedButton
// ---------------------------------------------------------------------------

LedButton::LedButton (juce::AudioProcessorValueTreeState& state, Param p, const juce::String& label,
                      juce::Colour onCol)
    : juce::Button (label),
      param (p),
      labelText (label.isNotEmpty() ? label : juce::String (paramInfo (p).name)),
      onColour (onCol)
{
    setClickingTogglesState (true);
    setTooltip (juce::String (paramInfo (p).name));

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        state, paramInfo (p).id, *this);

    valueSource = state.getRawParameterValue (paramInfo (p).id);
}

void LedButton::refreshFromParameter()
{
    if (valueSource == nullptr)
        return;

    const bool on = valueSource->load() > 0.5f;

    if (on != getToggleState())
    {
        setToggleState (on, juce::dontSendNotification);
        repaint();
    }
}

void LedButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();

    juce::ColourGradient bg (on ? juce::Colour (0xff33261a) : juce::Colour (0xff1a1816),
                             bounds.getX(), bounds.getY(),
                             juce::Colour (0xff0c0b0a), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (on ? onColour.withAlpha (0.85f) : (highlighted ? Palette::brassDark : Palette::edge));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, on ? 1.4f : 1.0f);

    if (on)
    {
        g.setColour (onColour.withAlpha (0.13f));
        g.fillRoundedRectangle (bounds.reduced (2.0f), 4.0f);
    }

    const float ledSize = juce::jmin (9.0f, bounds.getHeight() * 0.32f);
    auto ledArea = juce::Rectangle<float> (ledSize * 1.6f, ledSize * 1.6f)
                       .withCentre ({ bounds.getX() + 13.0f, bounds.getCentreY() });
    paintLed (g, ledArea.withSizeKeepingCentre (ledSize, ledSize), onColour, on);

    g.setColour (on ? onColour.brighter (0.3f) : (down ? Palette::text : Palette::textDim));
    g.setFont (labelFont (juce::jlimit (8.0f, 11.0f, bounds.getHeight() * 0.34f)));
    g.drawText (upper (labelText), bounds.withTrimmedLeft (23.0f),
                juce::Justification::centredLeft, false);
}

// ---------------------------------------------------------------------------
// TabBar
// ---------------------------------------------------------------------------

void TabBar::setTabs (juce::StringArray tabNames)
{
    names = std::move (tabNames);
    active = juce::jlimit (0, juce::jmax (0, names.size() - 1), active);
    repaint();
}

void TabBar::setActive (int index, bool notify)
{
    const int clamped = juce::jlimit (0, juce::jmax (0, names.size() - 1), index);

    if (clamped == active)
        return;

    active = clamped;
    repaint();

    if (notify && onTabChanged != nullptr)
        onTabChanged (active);
}

juce::Rectangle<int> TabBar::tabBounds (int index) const
{
    if (names.isEmpty())
        return {};

    const int w = getWidth() / names.size();
    return { index * w, 0, w, getHeight() };
}

void TabBar::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff141210));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);

    for (int i = 0; i < names.size(); ++i)
    {
        const auto area = tabBounds (i).toFloat().reduced (2.0f, 2.0f);
        const bool isActive = i == active;

        if (isActive)
        {
            g.setColour (Palette::amberDim.withAlpha (0.55f));
            g.fillRoundedRectangle (area, 4.0f);
        }
        else if (i == hovered)
        {
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.fillRoundedRectangle (area, 4.0f);
        }

        g.setColour (isActive ? Palette::amberHot : Palette::textDim);
        g.setFont (labelFont (juce::jlimit (8.5f, 11.0f, area.getHeight() * 0.46f)));
        g.drawText (names[i].toUpperCase(), area, juce::Justification::centred, false);
    }
}

void TabBar::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < names.size(); ++i)
        if (tabBounds (i).contains (e.getPosition()))
        {
            setActive (i, true);
            return;
        }
}

void TabBar::mouseMove (const juce::MouseEvent& e)
{
    int newHover = -1;

    for (int i = 0; i < names.size(); ++i)
        if (tabBounds (i).contains (e.getPosition()))
            newHover = i;

    if (newHover != hovered)
    {
        hovered = newHover;
        repaint();
    }
}

void TabBar::mouseExit (const juce::MouseEvent&)
{
    if (hovered != -1)
    {
        hovered = -1;
        repaint();
    }
}

} // namespace mkdub::ui
