#include "PluginEditor.h"

#include "UI/Pages.h"

namespace
{
    constexpr int kBaseWidth = 1240;
    constexpr int kBaseHeight = 780;

    const juce::Rectangle<int> kLeftCard { 8, 54, 404, 640 };
    const juce::Rectangle<int> kConsoleCard { 416, 54, 396, 640 };
    const juce::Rectangle<int> kRightCard { 820, 54, 412, 640 };
    const juce::Rectangle<int> kFooter { 8, 702, 1224, 70 };

    juce::Rectangle<int> pageArea (juce::Rectangle<int> card)
    {
        auto area = card.reduced (8, 0);
        area.removeFromTop (28);
        area = area.withTrimmedBottom (6);
        return area;
    }
} // namespace

// ---------------------------------------------------------------------------
// Canvas
// ---------------------------------------------------------------------------

class DubMachineAudioProcessorEditor::Canvas final : public juce::Component
{
public:
    explicit Canvas (DubMachineAudioProcessorEditor& ownerEditor) : editor (ownerEditor) {}

    void paint (juce::Graphics& g) override { editor.paintCanvas (g); }

private:
    DubMachineAudioProcessorEditor& editor;
};

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

DubMachineAudioProcessorEditor::DubMachineAudioProcessorEditor (DubMachineAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    setOpaque (true);
    setResizable (true, true);
    setResizeLimits (860, 541, 2480, 1560);

    if (auto* limiter = getConstrainer())
        limiter->setFixedAspectRatio ((double) kBaseWidth / (double) kBaseHeight);

    canvas = std::make_unique<Canvas> (*this);
    canvas->setBounds (0, 0, kBaseWidth, kBaseHeight);
    addAndMakeVisible (*canvas);

    // ---- header ----------------------------------------------------------
    auto addHeaderButton = [this] (juce::TextButton& button, juce::Rectangle<int> bounds)
    {
        button.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff231f1b));
        button.setColour (juce::TextButton::buttonOnColourId, mkdub::ui::Palette::amberDim);
        button.setColour (juce::TextButton::textColourOffId, mkdub::ui::Palette::text);
        button.setColour (juce::TextButton::textColourOnId, mkdub::ui::Palette::amberHot);
        button.setBounds (bounds);
        canvas->addAndMakeVisible (button);
    };

    addHeaderButton (prevButton, { 268, 12, 28, 26 });
    addHeaderButton (nextButton, { 298, 12, 28, 26 });
    addHeaderButton (presetButton, { 332, 12, 300, 26 });
    addHeaderButton (saveButton, { 638, 12, 56, 26 });
    addHeaderButton (loadButton, { 698, 12, 56, 26 });
    addHeaderButton (learnButton, { 760, 12, 62, 26 });

    prevButton.onClick = [this]
    {
        const int count = mkdub::getNumFactoryPresets();
        const int current = processor.getCurrentPresetIndex();
        processor.loadFactoryPreset ((current - 1 + count) % count);
    refreshPresetLabel();
        refreshWidgets (*canvas);
    };

    nextButton.onClick = [this]
    {
        const int count = mkdub::getNumFactoryPresets();
        const int current = processor.getCurrentPresetIndex();
        processor.loadFactoryPreset ((current + 1) % count);
        refreshPresetLabel();
        refreshWidgets (*canvas);
    };

    presetButton.onClick = [this] { showPresetMenu(); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { loadPreset(); };
    learnButton.onClick = [this] { processor.endMidiLearn(); refreshPresetLabel(); };

    statusLabel.setFont (mkdub::ui::valueFont (10.5f));
    statusLabel.setColour (juce::Label::textColourId, mkdub::ui::Palette::textDim);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setBounds (832, 12, 300, 26);
    statusLabel.setInterceptsMouseClicks (false, false);
    canvas->addAndMakeVisible (statusLabel);

    // ---- meters and analysers -------------------------------------------
    meter = std::make_unique<mkdub::ui::LevelMeter> (processor.getEngine());
    meter->setBounds (1148, 8, 76, 32);
    canvas->addAndMakeVisible (*meter);

    scope = std::make_unique<mkdub::ui::ScopeDisplay> (processor.getEngine());
    scope->setBounds (428, 82, 372, 56);
    canvas->addAndMakeVisible (*scope);

    echoViz = std::make_unique<mkdub::ui::EchoVisualiser> (processor.getEngine());
    echoViz->setBounds (428, 144, 372, 62);
    canvas->addAndMakeVisible (*echoViz);

    // ---- dub console ----------------------------------------------------
    addConsoleKnob (mkdub::Param::echoTime,    { 426, 212, 90, 104 });
    addConsoleKnob (mkdub::Param::echoFeedback,{ 518, 212, 90, 104 });
    addConsoleKnob (mkdub::Param::dubDepth,    { 610, 212, 90, 104 });
    addConsoleKnob (mkdub::Param::echoDrive,   { 702, 212, 90, 104 });

    addConsoleKnob (mkdub::Param::echoSend,    { 426, 320, 72, 84 });
    addConsoleKnob (mkdub::Param::echoReturn,  { 500, 320, 72, 84 });
    addConsoleKnob (mkdub::Param::echoTone,    { 574, 320, 72, 84 });
    addConsoleKnob (mkdub::Param::tapeAge,     { 648, 320, 72, 84 });
    addConsoleKnob (mkdub::Param::wowFlutter,  { 722, 320, 72, 84 });

    addConsoleKnob (mkdub::Param::headSpread,  { 426, 408, 80, 84 });
    addConsoleKnob (mkdub::Param::echoWidth,   { 510, 408, 80, 84 });
    addConsoleChoice (mkdub::Param::echoMode,  { 596, 412, 112, 38 }, "Machine");
    addConsoleKnob (mkdub::Param::echoHeads,   { 714, 404, 86, 88 });

    addConsoleSwitch (mkdub::Param::freeze,       { 426, 496, 90, 30 }, "Freeze", mkdub::ui::Palette::amber);
    addConsoleSwitch (mkdub::Param::infiniteEcho, { 520, 496, 90, 30 }, "Infinite", mkdub::ui::Palette::red);
    addConsoleSwitch (mkdub::Param::killSwitch,   { 614, 496, 90, 30 }, "Kill", mkdub::ui::Palette::red);
    addConsoleChoice (mkdub::Param::dubFilterMode,{ 708, 494, 92, 36 }, "Filter");

    addConsoleKnob (mkdub::Param::dubFilterCutoff, { 426, 534, 100, 92 });
    addConsoleKnob (mkdub::Param::dubFilterReso,   { 528, 540, 78, 86 });
    addConsoleKnob (mkdub::Param::dubFilterLfo,    { 610, 540, 78, 86 });
    addConsoleKnob (mkdub::Param::dubFilterRate,   { 692, 540, 78, 86 });

    // ---- tab pages ------------------------------------------------------
    leftTabs.setTabs ({ "Osc", "Filter", "Voicing" });
    leftTabs.setBounds (kLeftCard.getX() + 8, kLeftCard.getY() + 4, kLeftCard.getWidth() - 16, 22);
    leftTabs.onTabChanged = [this] (int index) { setLeftPage (index); };
    canvas->addAndMakeVisible (leftTabs);

    rightTabs.setTabs ({ "Space", "Mod FX", "LFO", "Colour", "Matrix" });
    rightTabs.setBounds (kRightCard.getX() + 8, kRightCard.getY() + 4, kRightCard.getWidth() - 16, 22);
    rightTabs.onTabChanged = [this] (int index) { setRightPage (index); };
    canvas->addAndMakeVisible (rightTabs);

    synthPage.reset (mkdub::ui::createSynthPage (processor.apvts));
    filterPage.reset (mkdub::ui::createFilterPage (processor.apvts));
    voicePage.reset (mkdub::ui::createVoicePage (processor.apvts));

    spacePage.reset (mkdub::ui::createSpacePage (processor.apvts));
    modFxPage.reset (mkdub::ui::createModFxPage (processor.apvts));
    lfoPage.reset (mkdub::ui::createLfoPage (processor.apvts));
    colourPage.reset (mkdub::ui::createColourPage (processor.apvts));
    matrixPage.reset (mkdub::ui::createMatrixPage (processor.apvts));

    for (auto* page : { synthPage.get(), filterPage.get(), voicePage.get() })
    {
        page->setBounds (pageArea (kLeftCard));
        canvas->addChildComponent (*page);
    }

    for (auto* page : { spacePage.get(), modFxPage.get(), lfoPage.get(), colourPage.get(), matrixPage.get() })
    {
        page->setBounds (pageArea (kRightCard));
        canvas->addChildComponent (*page);
    }

    setLeftPage (0);
    setRightPage (0);

    // ---- virtual keyboard ------------------------------------------------
    keyboard = std::make_unique<juce::MidiKeyboardComponent> (
        processor.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard);
    keyboard->setKeyWidth (31.0f);
    keyboard->setAvailableRange (36, 72);
    keyboard->setOctaveForMiddleC (5);
    keyboard->setScrollButtonsVisible (false);
    keyboard->setLowestVisibleKey (36);
    keyboard->setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffded6c8));
    keyboard->setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff131110));
    keyboard->setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff2b2620));
    keyboard->setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId,
                         mkdub::ui::Palette::amber.withAlpha (0.28f));
    keyboard->setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId,
                         mkdub::ui::Palette::amber.withAlpha (0.62f));
    keyboard->setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard->setBounds (kFooter.getX() + 6, kFooter.getY() + 5, 900, kFooter.getHeight() - 10);
    canvas->addAndMakeVisible (*keyboard);

    // ---- MIDI learn hooks ------------------------------------------------
    mkdub::ui::midiLearnHooks.learn = [this] (int index)
    {
        processor.beginMidiLearn (index);
        refreshPresetLabel();
    };

    mkdub::ui::midiLearnHooks.clear = [this] (int index)
    {
        processor.clearMidiMapping (index);
        refreshPresetLabel();
    };

    mkdub::ui::midiLearnHooks.query = [this] (int index) { return processor.getMappedCc (index); };

    refreshPresetLabel();
    setSize (processor.editorWidth, processor.editorHeight);
    startTimerHz (12);
}

DubMachineAudioProcessorEditor::~DubMachineAudioProcessorEditor()
{
    stopTimer();
    mkdub::ui::midiLearnHooks = {};
    setLookAndFeel (nullptr);
}

// ---------------------------------------------------------------------------
// Console helpers
// ---------------------------------------------------------------------------

void DubMachineAudioProcessorEditor::addConsoleKnob (mkdub::Param p, juce::Rectangle<int> bounds)
{
    auto knob = std::make_unique<mkdub::ui::DubKnob> (processor.apvts, p);
    knob->setBounds (bounds);
    canvas->addAndMakeVisible (*knob);
    consoleKnobs.push_back (std::move (knob));
}

void DubMachineAudioProcessorEditor::addConsoleChoice (mkdub::Param p, juce::Rectangle<int> bounds,
                                                       const juce::String& label)
{
    auto choice = std::make_unique<mkdub::ui::DubChoice> (processor.apvts, p, label);
    choice->setBounds (bounds);
    canvas->addAndMakeVisible (*choice);
    consoleChoices.push_back (std::move (choice));
}

void DubMachineAudioProcessorEditor::addConsoleSwitch (mkdub::Param p, juce::Rectangle<int> bounds,
                                                       const juce::String& label, juce::Colour colour)
{
    auto button = std::make_unique<mkdub::ui::LedButton> (processor.apvts, p, label, colour);
    button->setBounds (bounds);
    canvas->addAndMakeVisible (*button);
    consoleSwitches.push_back (std::move (button));
}

// ---------------------------------------------------------------------------
// Page switching
// ---------------------------------------------------------------------------

void DubMachineAudioProcessorEditor::setLeftPage (int index)
{
    leftPageIndex = index;
    synthPage->setVisible (index == 0);
    filterPage->setVisible (index == 1);
    voicePage->setVisible (index == 2);
    leftTabs.setActive (index, false);
    canvas->repaint();
}

void DubMachineAudioProcessorEditor::setRightPage (int index)
{
    rightPageIndex = index;
    spacePage->setVisible (index == 0);
    modFxPage->setVisible (index == 1);
    lfoPage->setVisible (index == 2);
    colourPage->setVisible (index == 3);
    matrixPage->setVisible (index == 4);
    rightTabs.setActive (index, false);
    canvas->repaint();
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void DubMachineAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
}

void DubMachineAudioProcessorEditor::paintCanvas (juce::Graphics& g)
{
    using namespace mkdub::ui;

    paintFaceplate (g, { 0, 0, kBaseWidth, kBaseHeight });

    // ---- header ----------------------------------------------------------
    {
        auto header = juce::Rectangle<int> (0, 0, kBaseWidth, 50);
        juce::ColourGradient plate (juce::Colour (0xff221e1a), 0.0f, 0.0f,
                                    juce::Colour (0xff131110), 0.0f, 50.0f, false);
        g.setGradientFill (plate);
        g.fillRect (header);

        g.setColour (Palette::brassDark.withAlpha (0.8f));
        g.drawHorizontalLine (49, 0.0f, (float) kBaseWidth);

        // Brand.
        g.setColour (Palette::brass);
        g.fillRoundedRectangle (juce::Rectangle<float> (14.0f, 10.0f, 40.0f, 30.0f), 4.0f);
        g.setColour (juce::Colour (0xff191510));
        g.setFont (titleFont (17.0f));
        g.drawText ("MK", juce::Rectangle<float> (14.0f, 10.0f, 40.0f, 30.0f),
                    juce::Justification::centred, false);

        g.setColour (Palette::amberHot);
        g.setFont (titleFont (19.0f));
        g.drawText ("DUB MACHINE", 62, 7, 210, 22, juce::Justification::centredLeft, false);

        g.setColour (Palette::textFaint);
        g.setFont (valueFont (8.6f));
        g.drawText ("JAMAICAN DUB INSTRUMENT  -  TAPE ECHO  -  ANALOG SYNTHESIS",
                    62, 26, 320, 14, juce::Justification::centredLeft, false);

        g.setColour (Palette::textFaint);
        g.setFont (labelFont (8.5f));
        g.drawText ("OUT", 1120, 12, 26, 24, juce::Justification::centredRight, false);
    }

    // ---- cards -----------------------------------------------------------
    paintPanel (g, kLeftCard, "Synthesis Engine");
    paintPanel (g, kConsoleCard, "Dub Console", Palette::amberHot, true);
    paintPanel (g, kRightCard, "Space, Colour and Modulation");

    // ---- console captions ------------------------------------------------
    {
        // Section dividers only: the knob labels already name each group, and
        // captions here would collide with the row above.
        g.setColour (Palette::edge.withAlpha (0.55f));
        g.drawHorizontalLine (318, 428.0f, 800.0f);
        g.drawHorizontalLine (533, 428.0f, 800.0f);

        // Signal flow hint along the bottom of the console.
        g.setColour (Palette::textFaint);
        g.setFont (valueFont (8.4f));
        g.drawText ("VOICES > MOD > ECHO > SPRING/PLATE > SAT > FILTER > OUT",
                    428, 634, 372, 12, juce::Justification::centred, false);

        g.setColour (Palette::edge.withAlpha (0.55f));
        g.drawHorizontalLine (206, 428.0f, 800.0f);
    }

    // ---- footer ----------------------------------------------------------
    {
        auto footer = kFooter;
        g.setColour (juce::Colour (0xff1a1714));
        g.fillRoundedRectangle (footer.toFloat(), 6.0f);
        g.setColour (Palette::edge);
        g.drawRoundedRectangle (footer.toFloat().reduced (0.5f), 6.0f, 1.0f);

        g.setColour (Palette::textFaint);
        g.setFont (labelFont (8.6f));
        g.drawText ("PLAY", footer.getX() + 8, footer.getY() + 2, 60, 10,
                    juce::Justification::topLeft, false);

        // Preset and MIDI learn readout on the right of the keyboard.
        g.setColour (Palette::textDim);
        g.setFont (valueFont (9.5f));
        g.drawText ("CURRENT PATCH", 920, footer.getY() + 10, 300, 12,
                    juce::Justification::topLeft, false);

        g.setColour (Palette::amberHot);
        g.setFont (titleFont (13.0f));
        g.drawText (processor.getPresetName(), 920, footer.getY() + 24, 300, 18,
                    juce::Justification::topLeft, false);

        g.setColour (Palette::textFaint);
        g.setFont (valueFont (8.6f));
        g.drawText ("SHIFT-CLICK OR RIGHT-CLICK A KNOB TO MIDI LEARN",
                    920, footer.getY() + 44, 300, 12, juce::Justification::topLeft, false);
    }
}

// ---------------------------------------------------------------------------
// Resizing
// ---------------------------------------------------------------------------

void DubMachineAudioProcessorEditor::resized()
{
    // resized() can run before the canvas exists (setResizeLimits triggers a
    // bounds constraint during construction).
    if (canvas == nullptr)
        return;

    const auto area = getLocalBounds();
    const float scale = juce::jmin ((float) area.getWidth() / (float) kBaseWidth,
                                    (float) area.getHeight() / (float) kBaseHeight);

    const float offsetX = ((float) area.getWidth() - (float) kBaseWidth * scale) * 0.5f;
    const float offsetY = ((float) area.getHeight() - (float) kBaseHeight * scale) * 0.5f;

    canvas->setBounds (0, 0, kBaseWidth, kBaseHeight);
    canvas->setTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));

    processor.editorWidth = area.getWidth();
    processor.editorHeight = area.getHeight();
}

// ---------------------------------------------------------------------------
// Presets and status
// ---------------------------------------------------------------------------

void DubMachineAudioProcessorEditor::showPresetMenu()
{
    juce::PopupMenu menu;

    const auto names = processor.getFactoryPresetNames();
    const int current = processor.getCurrentPresetIndex();

    for (int i = 0; i < names.size(); ++i)
    {
        juce::String label = names[i];

        if (i < mkdub::getNumFactoryPresets())
            label += "   (" + juce::String (mkdub::getFactoryPreset (i).category) + ")";

        menu.addItem (i + 1, label, true, i == current);
    }

    menu.addSeparator();
    menu.addItem (9001, "Save Preset As...");
    menu.addItem (9002, "Load Preset...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton),
                        [this] (int result)
                        {
                            if (result <= 0)
                                return;

                            if (result <= mkdub::getNumFactoryPresets())
                            {
                                processor.loadFactoryPreset (result - 1);
                                refreshPresetLabel();
                                refreshWidgets (*canvas);
                            }
                            else if (result == 9001)
                            {
                                savePreset();
                            }
                            else if (result == 9002)
                            {
                                loadPreset();
                            }
                        });
}

void DubMachineAudioProcessorEditor::savePreset()
{
    const auto directory = DubMachineAudioProcessor::getUserPresetDirectory();
    directory.createDirectory();

    auto defaultFile = directory.getChildFile (processor.getPresetName().replaceCharacters ("/\\:*?\"<>|", "_")
                                               + ".mkdubpreset");

    auto chooser = std::make_shared<juce::FileChooser> ("Save Dub Machine preset", defaultFile,
                                                        "*.mkdubpreset");

    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                              | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, chooser, directory] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();

                              if (file == juce::File())
                                  return;

                              if (! file.hasFileExtension ("mkdubpreset"))
                                  file = file.withFileExtension (".mkdubpreset");

                              const bool ok = processor.savePresetToFile (file);
                              statusLabel.setText (ok ? "Saved " + file.getFileName()
                                                      : "Could not save preset",
                                                   juce::dontSendNotification);
                              juce::ignoreUnused (directory);
                          });
}

void DubMachineAudioProcessorEditor::loadPreset()
{
    const auto directory = DubMachineAudioProcessor::getUserPresetDirectory();
    directory.createDirectory();

    auto chooser = std::make_shared<juce::FileChooser> ("Load Dub Machine preset", directory,
                                                        "*.mkdubpreset");

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles,
                          [this, chooser] (const juce::FileChooser& fc)
                          {
                              auto file = fc.getResult();

                              if (file == juce::File())
                                  return;

                              const bool ok = processor.loadPresetFromFile (file);
                              statusLabel.setText (ok ? "Loaded " + file.getFileName()
                                                      : "Not a Dub Machine preset",
                                                   juce::dontSendNotification);
                              refreshPresetLabel();
                              refreshWidgets (*canvas);
                          });
}

void DubMachineAudioProcessorEditor::refreshPresetLabel()
{
    const auto name = processor.getPresetName();
    presetButton.setButtonText (name.isNotEmpty() ? name : "Init Patch");

    const auto learn = processor.getMidiLearnStatus();

    if (learn.isNotEmpty())
    {
        statusLabel.setColour (juce::Label::textColourId, mkdub::ui::Palette::amber);
        statusLabel.setText (learn, juce::dontSendNotification);
        learnButton.setToggleState (true, juce::dontSendNotification);
    }
    else
    {
        statusLabel.setColour (juce::Label::textColourId, mkdub::ui::Palette::textDim);

        const int ccCount = [this]
        {
            int n = 0;

            for (int i = 0; i < mkdub::kNumParams; ++i)
                if (processor.getMappedCc (i) >= 0)
                    ++n;

            return n;
        }();

        statusLabel.setText (ccCount > 0 ? juce::String (ccCount) + " MIDI CC mapped"
                                         : juce::String ("Ready"),
                             juce::dontSendNotification);
        learnButton.setToggleState (false, juce::dontSendNotification);
    }

    canvas->repaint();
}

// ---------------------------------------------------------------------------
// Parameter sync
// ---------------------------------------------------------------------------

void DubMachineAudioProcessorEditor::refreshWidgets (juce::Component& parent)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* refresher = dynamic_cast<mkdub::ui::ParameterRefresher*> (child))
            refresher->refreshFromParameter();

        refreshWidgets (*child);
    }
}

void DubMachineAudioProcessorEditor::timerCallback()
{
    const uint32_t activity = processor.midiActivity.load();

    if (activity != lastMidiActivity)
    {
        lastMidiActivity = activity;
        refreshWidgets (*canvas);
    }

    if (++statusTicks >= 6)
    {
        statusTicks = 0;
        refreshPresetLabel();
    }
}
