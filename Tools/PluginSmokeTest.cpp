// Headless wrapper test: drives the real AudioProcessor the way a host would.
//
// Verifies that the JUCE layer (parameter tree, MIDI handling, preset files,
// state save/restore and the editor) is wired up correctly on top of the DSP
// core, without needing a DAW.

#include "Plugin/PluginProcessor.h"
#include "UI/Widgets.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_graphics/juce_graphics.h>

#include <atomic>
#include <thread>

namespace
{
    int failures = 0;

    void check (bool condition, const char* message)
    {
        if (condition)
        {
            std::printf ("  [ ok ] %s\n", message);
        }
        else
        {
            std::printf ("  [FAIL] %s\n", message);
            ++failures;
        }
    }

    float renderWithNote (DubMachineAudioProcessor& processor, int note, double seconds,
                          std::vector<float>* captured = nullptr)
    {
        const double sr = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
        const int blockSize = 512;
        const int blocks = (int) (seconds * sr / (double) blockSize);

        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.9f), 0);

        float peak = 0.0f;

        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            processor.processBlock (buffer, midi);
            midi.clear();

            if (captured != nullptr)
                for (int i = 0; i < blockSize; ++i)
                    captured->push_back (buffer.getSample (0, i));

            peak = juce::jmax (peak, buffer.getMagnitude (0, 0, blockSize));
        }

        juce::MidiBuffer stop;
        stop.addEvent (juce::MidiMessage::noteOff (1, note), 0);

        for (int b = 0; b < 20; ++b)
        {
            buffer.clear();
            processor.processBlock (buffer, stop);
            stop.clear();
        }

        return peak;
    }

    void testParameterTree (DubMachineAudioProcessor& processor)
    {
        check (processor.apvts.processor.getParameters().size() == mkdub::kNumParams,
               "all parameters are registered with the host");

        int choiceCount = 0;
        int missing = 0;

        for (int i = 0; i < mkdub::kNumParams; ++i)
        {
            auto* param = processor.apvts.getParameter (mkdub::paramInfo (i).id);

            if (param == nullptr)
            {
                std::printf ("  missing parameter: %s\n", mkdub::paramInfo (i).id);
                ++missing;
                continue;
            }

            if (dynamic_cast<juce::AudioParameterChoice*> (param) != nullptr)
                ++choiceCount;
        }

        check (missing == 0, "every parameter is reachable by id");
        check (choiceCount > 15, "discrete parameters are exposed as choice parameters");
    }

    void testPresetFiles (DubMachineAudioProcessor& processor)
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                       .getChildFile ("mkdubmachine-smoke");
        dir.createDirectory();

        auto file = dir.getChildFile ("roundtrip.mkdubpreset");

        check (processor.savePresetToFile (file), "preset writes to disk");

        const float before = processor.apvts.getRawParameterValue ("cutoff")->load();

        processor.loadFactoryPreset (7);
        const float changed = processor.apvts.getRawParameterValue ("cutoff")->load();

        check (std::abs (before - changed) > 0.001f, "loading a preset changes parameters");

        check (processor.loadPresetFromFile (file), "preset reads back from disk");

        const float restored = processor.apvts.getRawParameterValue ("cutoff")->load();
        check (std::abs (restored - before) < 0.001f, "preset round trip restores values");

        file.deleteFile();
        dir.deleteRecursively();
    }

    void testStateRoundTrip (DubMachineAudioProcessor& processor)
    {
        processor.loadFactoryPreset (3);

        juce::MemoryBlock state;
        processor.getStateInformation (state);

        check (state.getSize() > 1000, "state serialises");

        const juce::String nameBefore = processor.getPresetName();

        processor.loadFactoryPreset (0);
        check (processor.getPresetName() != nameBefore, "program change switches presets");

        processor.setStateInformation (state.getData(), (int) state.getSize());

        check (processor.getPresetName() == nameBefore, "state restore brings the preset back");
    }

    void testMidiLearn (DubMachineAudioProcessor& processor)
    {
        const int target = (int) mkdub::Param::echoFeedback;
        processor.beginMidiLearn (target);

        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 21, 100), 0);

        buffer.clear();
        processor.processBlock (buffer, midi);

        check (processor.getMappedCc (target) == 21, "MIDI learn captures the CC number");

        processor.endMidiLearn();
        processor.clearMidiMapping (target);
        check (processor.getMappedCc (target) == -1, "MIDI mapping can be cleared");
    }

    void testEditor (DubMachineAudioProcessor& processor)
    {
        auto* editor = processor.createEditorIfNeeded();

        check (editor != nullptr, "editor constructs");

        if (editor == nullptr)
            return;

        check (editor->getWidth() > 600 && editor->getHeight() > 400, "editor has a sensible size");

        editor->setSize (1000, 630);
        check (editor->getWidth() == 1000, "editor is resizable");

        processor.editorBeingDeleted (editor);
    }

    void collectTabBars (juce::Component& parent, juce::Array<mkdub::ui::TabBar*>& bars)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* bar = dynamic_cast<mkdub::ui::TabBar*> (child))
                bars.add (bar);

            collectTabBars (*child, bars);
        }
    }

    void writeSnapshot (juce::Component& editor, const juce::File& file)
    {
        auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;

        if (stream.openedOk())
            png.writeImageToStream (image, stream);
    }

    // Renders the whole interface offscreen for every tab, so the layout can be
    // inspected (and regressions caught) without a windowing system.
    void testEditorSnapshots (DubMachineAudioProcessor& processor)
    {
        auto* editor = processor.createEditorIfNeeded();

        if (editor == nullptr)
            return;

        editor->setSize (1240, 780);

        auto outDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                          .getParentDirectory()
                          .getChildFile ("ui-snapshots");
        outDir.createDirectory();

        juce::Array<mkdub::ui::TabBar*> bars;
        collectTabBars (*editor, bars);

        check (bars.size() == 2, "editor exposes two tab bars");

        writeSnapshot (*editor, outDir.getChildFile ("00-default.png"));

        int shot = 0;

        for (auto* bar : bars)
        {
            for (int i = 0; i < 5; ++i)
            {
                if (bar == bars.getUnchecked (0) && i > 2)
                    break;

                bar->setActive (i, true);
                writeSnapshot (*editor, outDir.getChildFile (juce::String (++shot).paddedLeft ('0', 2)
                                                             + (bar == bars.getUnchecked (0) ? "-left" : "-right")
                                                             + juce::String (i) + ".png"));
            }
        }

        check (shot >= 6, "tab pages render offscreen");
        std::printf ("    snapshots written to %s\n", outDir.getFullPathName().toRawUTF8());

        processor.editorBeingDeleted (editor);
    }

    // Mirrors pluginval's "Parameter thread safety" test: parameters are moved
    // from background threads while audio is processed and state is saved.
    void testThreadSafety (DubMachineAudioProcessor& processor)
    {
        std::atomic<bool> quit { false };
        std::atomic<int> parameterWrites { 0 };
        std::atomic<int> stateSaves { 0 };

        auto jitterThread = [&processor, &quit, &parameterWrites] (uint32_t seed)
        {
            while (! quit.load())
            {
                seed = seed * 1664525u + 1013904223u;
                const int index = (int) ((seed >> 8) % (uint32_t) mkdub::kNumParams);
                auto* param = processor.apvts.getParameter (mkdub::paramInfo (index).id);

                if (param != nullptr)
                {
                    param->setValueNotifyingHost ((float) ((seed >> 16) & 0xffff) / 65535.0f);
                    parameterWrites.fetch_add (1);
                }
            }
        };

        auto stateThread = [&processor, &quit, &stateSaves]
        {
            juce::MemoryBlock block;

            while (! quit.load())
            {
                processor.getStateInformation (block);
                processor.setStateInformation (block.getData(), (int) block.getSize());
                stateSaves.fetch_add (1);
            }
        };

        auto processBlocks = [&processor] (int blocks)
        {
            const int blockSize = 256;
            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.8f), 0);

            for (int b = 0; b < blocks; ++b)
            {
                buffer.clear();
                processor.processBlock (buffer, midi);
                midi.clear();
            }
        };

        // Phase 0: single background writer, no audio thread.
        {
            std::thread t1 (jitterThread, 12345u);
            juce::Thread::sleep (60);
            quit.store (true);
            t1.join();
            quit.store (false);
            std::printf ("    phase 0 (one writer, no audio): %d writes\n", parameterWrites.load());
        }

        // Phase 0b: two writers, no audio thread.
        {
            std::thread t1 (jitterThread, 111u);
            std::thread t2 (jitterThread, 222u);
            juce::Thread::sleep (60);
            quit.store (true);
            t1.join();
            t2.join();
            quit.store (false);
            std::printf ("    phase 0b (two writers, no audio): %d writes\n", parameterWrites.load());
        }

        // Phase 1: parameter writes plus audio processing.
        {
            std::thread t1 (jitterThread, 12345u);
            std::thread t2 (jitterThread, 98765u);
            processBlocks (120);
            quit.store (true);
            t1.join();
            t2.join();
            quit.store (false);
            std::printf ("    phase 1 (parameter writes + audio): %d writes\n", parameterWrites.load());
        }

        // Phase 2: state save/restore only.
        {
            std::thread t3 (stateThread);
            processBlocks (120);
            quit.store (true);
            t3.join();
            quit.store (false);
            std::printf ("    phase 2 (state): %d round trips\n", stateSaves.load());
        }

        // Phase 3: both at once.
        {
            std::thread t1 (jitterThread, 555u);
            std::thread t2 (jitterThread, 777u);
            std::thread t3 (stateThread);
            processBlocks (120);
            quit.store (true);
            t1.join();
            t2.join();
            t3.join();
            std::printf ("    phase 3 (combined): %d writes, %d round trips\n",
                         parameterWrites.load(), stateSaves.load());
        }

        check (parameterWrites.load() > 100, "parameters can be moved from background threads");
        check (stateSaves.load() > 1, "state can be saved and restored from background threads");
    }
} // namespace

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);

    juce::ScopedJuceInitialiser_GUI juceInitialiser;

    std::printf ("MK Dub Machine plugin smoke test\n");
    std::printf ("================================\n");
    std::printf ("built %s %s\n", __DATE__, __TIME__);

    {
        DubMachineAudioProcessor processor;

        std::printf ("-- constructing processor\n");
        processor.setPlayConfigDetails (0, 2, 48000.0, 512);
        processor.prepareToPlay (48000.0, 512);

        check (processor.getName() == juce::String ("MK Dub Machine"), "plugin reports its name");
        check (processor.getNumPrograms() == mkdub::getNumFactoryPresets(),
               "host program list matches the factory presets");
        check (processor.acceptsMidi(), "plugin accepts MIDI");

        std::printf ("-- parameters\n");
        testParameterTree (processor);

        std::printf ("-- processBlock\n");
        const float peak = renderWithNote (processor, 45, 1.2);
        check (peak > 0.01f, "processBlock renders audible output");
        check (peak <= 1.0001f, "output never exceeds full scale");

        std::printf ("-- preset files\n");
        testPresetFiles (processor);

        std::printf ("-- state\n");
        testStateRoundTrip (processor);

        std::printf ("-- midi learn\n");
        testMidiLearn (processor);

        std::printf ("-- thread safety\n");
        testThreadSafety (processor);

        std::printf ("-- editor\n");
        testEditor (processor);

        std::printf ("-- editor snapshots\n");
        testEditorSnapshots (processor);

        std::printf ("-- release\n");
        processor.releaseResources();
    }

    // Mono operation must work as well.
    {
        DubMachineAudioProcessor mono;

        mono.setPlayConfigDetails (0, 1, 44100.0, 256);
        mono.prepareToPlay (44100.0, 256);

        juce::AudioBuffer<float> buffer (1, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);

        float peak = 0.0f;

        for (int b = 0; b < 60; ++b)
        {
            buffer.clear();
            mono.processBlock (buffer, midi);
            midi.clear();
            peak = juce::jmax (peak, buffer.getMagnitude (0, 0, 256));
        }

        check (peak > 0.005f, "mono bus layout renders audio");
        check (peak <= 1.0001f, "mono output is bounded");
    }

    std::printf ("================================\n");

    if (failures == 0)
    {
        std::printf ("All smoke checks passed.\n");
        return 0;
    }

    std::printf ("%d smoke check(s) failed.\n", failures);
    return 1;
}
