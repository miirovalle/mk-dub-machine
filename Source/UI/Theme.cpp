#include "Theme.h"

namespace mkdub::ui
{

juce::Font labelFont (float height)
{
    return juce::Font (juce::FontOptions (height, juce::Font::bold));
}

juce::Font valueFont (float height)
{
    return juce::Font (juce::FontOptions (height, juce::Font::plain));
}

juce::Font titleFont (float height)
{
    return juce::Font (juce::FontOptions (height, juce::Font::bold));
}

void paintFaceplate (juce::Graphics& g, juce::Rectangle<int> area)
{
    juce::ColourGradient gradient (juce::Colour (0xff232020), 0.0f, (float) area.getY(),
                                   juce::Colour (0xff0b0a0a), 0.0f, (float) area.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRect (area);

    // Brushed metal streaks.
    g.setColour (juce::Colours::white.withAlpha (0.012f));

    for (int x = area.getX(); x < area.getRight(); x += 3)
        g.drawVerticalLine (x, (float) area.getY(), (float) area.getBottom());

    // Warm light from the top edge.
    juce::ColourGradient key (Palette::amber.withAlpha (0.055f), (float) area.getCentreX(), (float) area.getY(),
                              juce::Colours::transparentBlack, (float) area.getCentreX(), (float) area.getY() + 180.0f,
                              false);
    g.setGradientFill (key);
    g.fillRect (area);
}

void paintScrew (juce::Graphics& g, juce::Point<float> centre, float radius)
{
    g.setColour (juce::Colour (0xff0a0908));
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));

    g.setColour (juce::Colour (0xff3a342c));
    g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre), 1.0f);

    g.setColour (juce::Colour (0xff151311));
    g.drawLine (centre.x - radius * 0.55f, centre.y - radius * 0.2f,
                centre.x + radius * 0.55f, centre.y + radius * 0.2f, 1.4f);
}

void paintPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                 juce::Colour accent, bool active)
{
    const auto bounds = area.toFloat();

    juce::ColourGradient gradient (Palette::panelLight, bounds.getX(), bounds.getY(),
                                   Palette::panelDark, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, 7.0f);

    g.setColour (Palette::edge.withAlpha (0.9f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 7.0f, 1.0f);

    // Inner top highlight, the way a brushed panel catches the light.
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine (area.getY() + 1, bounds.getX() + 8.0f, bounds.getRight() - 8.0f);

    if (title.isNotEmpty())
    {
        auto titleArea = area.removeFromTop (22);

        g.setColour (accent.withAlpha (active ? 0.95f : 0.75f));
        g.setFont (titleFont (11.5f));
        g.drawText (title, titleArea.reduced (12, 0), juce::Justification::centredLeft, false);

        g.setColour (accent.withAlpha (0.22f));
        g.drawHorizontalLine (titleArea.getBottom() - 2, (float) titleArea.getX() + 10.0f,
                              (float) titleArea.getRight() - 10.0f);
    }

    // Corner screws.
    const float r = 3.2f;
    paintScrew (g, { bounds.getX() + 9.0f, bounds.getY() + 9.0f }, r);
    paintScrew (g, { bounds.getRight() - 9.0f, bounds.getY() + 9.0f }, r);
    paintScrew (g, { bounds.getX() + 9.0f, bounds.getBottom() - 9.0f }, r);
    paintScrew (g, { bounds.getRight() - 9.0f, bounds.getBottom() - 9.0f }, r);
}

void paintLed (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, bool on, float glow)
{
    if (on)
    {
        g.setColour (colour.withAlpha (0.22f * glow));
        g.fillEllipse (area.expanded (area.getWidth() * 0.9f));

        g.setColour (colour.withAlpha (0.45f * glow));
        g.fillEllipse (area.expanded (area.getWidth() * 0.35f));
    }

    g.setColour (on ? colour : colour.withAlpha (0.16f).darker (0.65f));
    g.fillEllipse (area);

    g.setColour (juce::Colours::white.withAlpha (on ? 0.55f : 0.12f));
    g.fillEllipse (area.reduced (area.getWidth() * 0.32f).translated (-area.getWidth() * 0.1f,
                                                                    -area.getHeight() * 0.12f));
}

// ---------------------------------------------------------------------------

DubLookAndFeel::DubLookAndFeel()
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff171513));
    setColour (juce::PopupMenu::textColourId, Palette::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::amberDim);
    setColour (juce::PopupMenu::highlightedTextColourId, Palette::amberHot);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1d1a17));
    setColour (juce::TooltipWindow::textColourId, Palette::amberHot);
    setColour (juce::TooltipWindow::outlineColourId, Palette::brassDark);
    setColour (juce::Label::textColourId, Palette::text);
    setColour (juce::TextButton::textColourOffId, Palette::text);
    setColour (juce::TextButton::textColourOnId, Palette::amberHot);
}

void DubLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (juce::Colour (0xff171513));
    g.setColour (Palette::brassDark);
    g.drawRect (0, 0, width, height, 1);
}

void DubLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                                        bool isSeparator, bool isActive, bool isHighlighted,
                                        bool isTicked, bool hasSubMenu, const juce::String& text,
                                        const juce::String& shortcutKeyText, const juce::Drawable* icon,
                                        const juce::Colour* textColour)
{
    juce::ignoreUnused (hasSubMenu, icon, shortcutKeyText);

    if (isSeparator)
    {
        g.setColour (Palette::edge);
        g.fillRect (area.reduced (8, 0).withHeight (1));
        return;
    }

    if (isHighlighted)
    {
        g.setColour (Palette::amberDim.withAlpha (0.65f));
        g.fillRect (area);
    }

    juce::Colour colour = textColour != nullptr ? *textColour : Palette::text;

    if (! isActive)
        colour = colour.withAlpha (0.4f);

    g.setColour (isHighlighted ? Palette::amberHot : colour);
    g.setFont (labelFont (12.5f));
    g.drawText (text, area.reduced (10, 0), juce::Justification::centredLeft, true);

    if (isTicked)
    {
        g.setColour (Palette::amber);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f)
                           .withCentre ({ (float) area.getRight() - 12.0f, (float) area.getCentreY() }));
    }
}

void DubLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    g.setColour (juce::Colour (0xff1d1a17));
    g.fillRoundedRectangle (0.0f, 0.0f, (float) width, (float) height, 4.0f);
    g.setColour (Palette::brassDark);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) width - 1.0f, (float) height - 1.0f, 4.0f, 1.0f);
    g.setColour (Palette::amberHot);
    g.setFont (valueFont (12.0f));
    g.drawFittedText (text, 8, 0, width - 16, height, juce::Justification::centredLeft, 2);
}

juce::Font DubLookAndFeel::getPopupMenuFont()
{
    return labelFont (12.5f);
}

juce::Font DubLookAndFeel::getLabelFont (juce::Label&)
{
    return valueFont (12.0f);
}

} // namespace mkdub::ui
