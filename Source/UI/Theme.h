#pragma once

// Visual language for the plug-in: dark charcoal faceplate, brass, warm amber
// LEDs. Everything the panels, knobs and displays draw comes from here so the
// whole interface stays consistent.

#include <juce_gui_basics/juce_gui_basics.h>

namespace mkdub::ui
{

namespace Palette
{
    const juce::Colour background   { 0xff0e0d0c };
    const juce::Colour panel        { 0xff1b1917 };
    const juce::Colour panelDark    { 0xff131211 };
    const juce::Colour panelLight   { 0xff272320 };
    const juce::Colour edge         { 0xff332d28 };
    const juce::Colour text         { 0xffe6dfd4 };
    const juce::Colour textDim      { 0xff918878 };
    const juce::Colour textFaint    { 0xff5d564c };
    const juce::Colour amber        { 0xffff9e3a };
    const juce::Colour amberHot     { 0xffffcf8a };
    const juce::Colour amberDim     { 0xff6e4519 };
    const juce::Colour red          { 0xffef5540 };
    const juce::Colour green        { 0xff74c882 };
    const juce::Colour brass        { 0xffc09a5e };
    const juce::Colour brassDark    { 0xff6b5433 };
}

juce::Font labelFont (float height);
juce::Font valueFont (float height);
juce::Font titleFont (float height);

// Draws the faceplate background for a whole editor.
void paintFaceplate (juce::Graphics& g, juce::Rectangle<int> area);

// A recessed panel with a brass caption bar and corner screws.
void paintPanel (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& title,
                 juce::Colour accent = Palette::amber, bool active = false);

void paintScrew (juce::Graphics& g, juce::Point<float> centre, float radius);

// Small illuminated indicator.
void paintLed (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, bool on,
               float glow = 1.0f);

class DubLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    DubLookAndFeel();

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                            const juce::Colour* textColour) override;
    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
};

} // namespace mkdub::ui
