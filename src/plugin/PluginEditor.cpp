#include "plugin/PluginEditor.h"

#include "core/NoteDisplay.h"
#include "core/NoteNames.h"
#include "core/StepPlanner.h"
#include "core/MidiRender.h"
#include "core/ParameterTable.h"
#include "plugin/ComputerKeyboard.h"
#include "plugin/MidiExport.h"
#include "plugin/AudioExport.h"
#include "plugin/PluginProcessor.h"

#include <juce_data_structures/juce_data_structures.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <fstream>

namespace heptachord
{
namespace
{
constexpr int kWindowWidth = 1000;
constexpr int kWindowHeight = 780;   // +116: Platz fuer Notenzeile + Piano-Roll (Entscheidung 114)
constexpr int kMargin = 12;
constexpr int kGap = 8;
constexpr int kHeaderHeight = 42;
constexpr int kGlobalHeight = 98;
constexpr int kVoicesHeight = 214;
constexpr int kPanelPadding = 8;
constexpr int kZoneTitleHeight = 14;

// Merkt sich nur den zuletzt genutzten VST3-Ordner (Entscheidung 100).
juce::File vst3SettingsFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
             .getChildFile ("Blakkmoon Audio")
             .getChildFile ("heptachord.ini");
}

juce::File rememberedVst3Folder()
{
    juce::PropertiesFile props (vst3SettingsFile(), juce::PropertiesFile::Options {});

    if (! props.isValidFile())
        return {};

    const juce::String path = props.getValue ("lastVst3Folder");
    const juce::File folder (path);
    return path.isNotEmpty() && folder.isDirectory() ? folder : juce::File {};
}

void rememberVst3Folder (const juce::File& folder)
{
    if (! folder.isDirectory())
        return;

    juce::PropertiesFile props (vst3SettingsFile(), juce::PropertiesFile::Options {});
    props.setValue ("lastVst3Folder", folder.getFullPathName());
    props.saveIfNeeded();
}

// Klaviatur-Geometrie: den notenabgeleiteten Bereich auf Oktavengrenzen
// (C..H) erweitern und auf eine bzw. zwei Oktaven begrenzen (Entscheidung 116).
// Der Core-Bereich bleibt unveraendert; nur die Zeichenlogik richtet danach.
notedisplay::PitchRange keyboardKeyRange (const notedisplay::PitchRange& derived,
                                          int inputNote, int width)
{
    const int note = inputNote > 0 ? std::clamp (inputNote, 0, 127) : 60;
    int low = (derived.lowest / 12) * 12;
    int high = ((derived.highest + 11) / 12) * 12 - 1;

    if (high - low > 23)
    {
        const int root = (note / 12) * 12;
        low = root - 12;
        high = root + 11;
    }

    if (high - low < 11)
        high = low + 11;

    // Schmale Fenster: nur eine Oktave, beginnend bei der Eingangsnote.
    if (width < 420)
    {
        low = (note / 12) * 12;
        high = low + 11;
    }

    low = std::clamp (low, 0, 127);
    high = std::clamp (high, low, 127);
    if (high - low < 11)
    {
        high = std::min (127, low + 11);
        low = std::max (0, high - 11);
    }

    return { low, high };
}

juce::String stepId (int index, const char* suffix)
{
    return "s" + juce::String (index + 1) + "." + suffix;
}

juce::String voiceId (int index, const char* suffix)
{
    return "h" + juce::String (index + 1) + "." + suffix;
}

// Bezeichnungsmodus (Decision 83): baut die Items einer Combo aus
// Anzeige-Labels neu auf und erhaelt die Auswahl (Indices bleiben stabil).
// fallbackIndex wird benutzt, wenn die Combo noch nichts ausgewählt hat - das ist beim
// ersten Aufbau der Fall, weil der ComboBoxAttachment die Auswahl setzt, bevor
// ueberhaupt Items existieren (Entscheidung 124).
void refreshChoiceItems (juce::ComboBox* box, int count,
                         const std::function<juce::String (int)>& labelFor,
                         int fallbackIndex = -1)
{
    if (box == nullptr)
        return;

    int selected = box->getSelectedItemIndex();
    if (selected < 0)
        selected = fallbackIndex;

    box->clear (juce::dontSendNotification);

    for (int i = 0; i < count; ++i)
        box->addItem (labelFor (i), i + 1);

    box->setSelectedItemIndex (selected, juce::dontSendNotification);
}

// Debug-Log fuer den Auto-Test (siehe InstrumentHost.cpp).
void autoLog (const juce::String& line)
{
    static const double start = juce::Time::getMillisecondCounterHiRes();
    const double ms = juce::Time::getMillisecondCounterHiRes() - start;
    std::ofstream out (debugLogFile().getFullPathName().toStdString(), std::ios::app);
    out << juce::String (ms, 0).toStdString() << "ms " << line.toStdString() << '\n';
}

// Nur fuer den Auto-Test: haelt ein geladenes, aber nicht als Instrument
// gesetztes VST am Leben (Kontroll-Experiment).
std::unique_ptr<Instrument> g_autoLoadedOnly;

struct VoiceProbe { const char* name; const char* id; };
constexpr VoiceProbe kChannelProbes[] = {
    { "THRU", "thru.enable" }, { "H1", "h1.enable" },
    { "H2", "h2.enable" }, { "H3", "h3.enable" }
};
} // namespace

Editor::Editor (Processor& processorToEdit)
    : AudioProcessorEditor (&processorToEdit), processor (processorToEdit)
{
    setLookAndFeel (&lookAndFeel);
    standalone = processor.isStandalone();

    // Der Container nimmt alle Controls auf und bleibt in Basis-Koordinaten.
    m_content.setBounds (0, 0, kWindowWidth, kWindowHeight);
    juce::Component::addAndMakeVisible (m_content);

    buildControls();

    factoryPresets = Preset::factoryPresets();

    presetBox = combos.add (new juce::ComboBox());
    presetBox->setJustificationType (juce::Justification::centredLeft);
    presetBox->setTooltip ("Preset laden");

    presetBox->setSelectedId (0, juce::dontSendNotification);
    presetBox->onChange = [this] { applySelectedPreset(); };

    // GUI-Zoom in festen Stufen (Standalone + VST3). Nur der Inhalts-
    // Container wird transformiert, die Editor-Groesse waechst linear mit.
    zoomBox = combos.add (new juce::ComboBox());
    zoomBox->setJustificationType (juce::Justification::centredLeft);
    zoomBox->addItem ("100 %", 1);
    zoomBox->addItem ("125 %", 2);
    zoomBox->addItem ("150 %", 3);
    zoomBox->addItem ("175 %", 4);
    zoomBox->addItem ("200 %", 5);
    zoomBox->setSelectedItemIndex (0, juce::dontSendNotification);
    zoomBox->setTooltip ("GUI-Zoom (Standalone + VST3)");
    zoomBox->onChange = [this]
    {
        const int idx = zoomBox->getSelectedItemIndex();
        m_zoomFactor = 1.0f + static_cast<float> (juce::jmax (0, idx)) * 0.25f;

        const int w = juce::roundToInt (static_cast<float> (kWindowWidth) * m_zoomFactor);
        const int h = juce::roundToInt (static_cast<float> (kWindowHeight) * m_zoomFactor);
        if (getWidth() != w || getHeight() != h)
            setSize (w, h);

        resized();
    };
    m_content.addAndMakeVisible (*zoomBox);
    m_content.addAndMakeVisible (*presetBox);

    m_content.addAndMakeVisible (resetButton);
    resetButton.setTooltip ("Setzt das Raster am naechsten Step-Rand auf Step 1");
    resetButton.onClick = [this] { processor.triggerReset(); };

    if (standalone)
    {
        m_content.addAndMakeVisible (transportButton);
        transportButton.onClick = [this]
        {
            processor.toggleStandaloneTransport();
            updateTransportButton();
        };

        m_content.addAndMakeVisible (exportButton);
        exportButton.setTooltip ("Zyklus-Export: den aktuellen Step-Zyklus als MIDI-Datei speichern (fester Seed 1)");
        exportButton.onClick = [this] { exportMidi(); };

        m_content.addAndMakeVisible (dragButton);
        dragButton.setTooltip ("Zyklus-Export: den MIDI-Zyklus in ein anderes Programm ziehen");
        dragButton.onDragStart = [this] { dragMidi(); };

        m_content.addAndMakeVisible (dragRecButton);
        dragRecButton.setTooltip ("Live-Aufnahme: die gesamte aufgenommene Aufnahme (alle Zyklen) ziehen");
        dragRecButton.onDragStart = [this] { dragRecording(); };

        m_content.addAndMakeVisible (wavButton);
        wavButton.setTooltip ("Zyklus-Export: den Zyklus als WAV rendern (Test-Synth)");
        wavButton.onClick = [this] { exportWav(); };

        notesButton.setTooltip ("Zyklus-Export: Notenfolge als MIDI + Text/CSV exportieren");
        notesButton.onClick = [this] { exportNotes(); };
        m_content.addAndMakeVisible (notesButton);

        recButton.setTooltip ("Live-Aufnahme: Aufnahme an der naechsten Step-Grenze starten (ersetzt den vorherigen Take)");
        recButton.onClick = [this]
        {
            if (processor.isRecording() || processor.isRecordingArmed())
                processor.stopRecording();
            else
                processor.startRecording();
            updateRecorderButtons();
        };
        m_content.addAndMakeVisible (recButton);

        playButton.setTooltip ("Live-Aufnahme abspielen (ohne Engine-Noten)");
        playButton.onClick = [this] { if (processor.isPlaying()) processor.stopPlayback(); else processor.startPlayback(); updateRecorderButtons(); };
        m_content.addAndMakeVisible (playButton);

        stopButton.setTooltip ("Stoppt Live-Aufnahme, Wiedergabe und Transport");
        stopButton.onClick = [this]
        {
            processor.stopRecording();
            processor.stopPlayback();

            // Auch den Transport anhalten - sonst laeuft die Step-Engine
            // weiter und der STOP-Knopf scheint wirkungslos zu sein.
            if (processor.isStandalonePlaying())
                processor.toggleStandaloneTransport();

            updateRecorderButtons();
            updateTransportButton();
            updateRecordingStatus();
        };
        m_content.addAndMakeVisible (stopButton);

        clearButton.setTooltip ("Live-Aufnahme loeschen");
        clearButton.onClick = [this] { processor.clearRecording(); updateRecorderButtons(); updateRecordingStatus(); };
        m_content.addAndMakeVisible (clearButton);

        saveRecordingButton.setTooltip ("Live-Aufnahme: alle Zyklen als MIDI-Datei speichern");
        saveRecordingButton.onClick = [this] { saveRecording(); };
        m_content.addAndMakeVisible (saveRecordingButton);

        recordingStatusLabel.setFont (juce::FontOptions (12.0f));
        recordingStatusLabel.setColour (juce::Label::textColourId, HeptachordLookAndFeel::accent());
        recordingStatusLabel.setJustificationType (juce::Justification::centredRight);
        m_content.addAndMakeVisible (recordingStatusLabel);

        recordingTargetBox = combos.add (new juce::ComboBox());
        recordingTargetBox->addItem ("Ziel: unbegrenzt", 1);
        recordingTargetBox->addItem ("Ziel: 1 Zyklus", 2);
        recordingTargetBox->addItem ("Ziel: 2 Zyklen", 3);
        recordingTargetBox->addItem ("Ziel: 4 Zyklen", 4);
        recordingTargetBox->addItem ("Ziel: 8 Zyklen", 5);
        recordingTargetBox->setSelectedItemIndex (0, juce::dontSendNotification);
        recordingTargetBox->setTooltip ("Auto-Stop nach dieser Anzahl Zyklen (unbegrenzt = bis STOP)");
        recordingTargetBox->onChange = [this]
        {
            static constexpr int targets[] = { 0, 1, 2, 4, 8 };
            const int index = recordingTargetBox->getSelectedItemIndex();
            processor.setRecordingTarget (index >= 0 && index < 5 ? targets[index] : 0);
            updateRecordingStatus();
        };
        m_content.addAndMakeVisible (recordingTargetBox);

        updateRecorderButtons();
        updateRecordingStatus();

        // Metronom-Schalter (Entscheidung 129): Zustand haengt am Processor,
        // nicht an Parametern - sie werden weder automatisiert noch gespeichert.
        const auto connectMetronomeToggle = [this] (juce::ToggleButton& button)
        {
            m_content.addAndMakeVisible (button);
            button.onClick = [this]
            {
                processor.setMetronome (metronomeClickButton.getToggleState(),
                                        metronomeKickButton.getToggleState(),
                                        metronomeHiHatButton.getToggleState(),
                                        metronomeHiHatClosedButton.getToggleState());
            };
        };

        metronomeClickButton.setTooltip ("Metronom: Klick auf jeden Viertel, Akzent auf 1 und 3 (laeuft nur mit dem Transport)");
        metronomeKickButton.setTooltip ("Rhythmus: Sine-Kick auf jeden Viertel, 4-to-the-floor (laeuft nur mit dem Transport)");
        metronomeHiHatButton.setTooltip ("Rhythmus: Open HiHat auf den Offbeats (laeuft nur mit dem Transport)");
        metronomeHiHatClosedButton.setTooltip ("Rhythmus: Closed HiHat auf den Offbeats, kurz und leicht (laeuft nur mit dem Transport)");
        connectMetronomeToggle (metronomeClickButton);
        connectMetronomeToggle (metronomeKickButton);
        connectMetronomeToggle (metronomeHiHatButton);
        connectMetronomeToggle (metronomeHiHatClosedButton);

        instrumentBox = combos.add (new juce::ComboBox());
        instrumentBox->setJustificationType (juce::Justification::centredLeft);
        instrumentBox->setTooltip ("Aktives Instrument (Standalone)");
        instrumentBox->addItem ("Interner Synth", 1);
        instrumentBox->setSelectedItemIndex (0, juce::dontSendNotification);
        instrumentBox->onChange = [this] { onInstrumentSelected (instrumentBox->getSelectedItemIndex()); };
        m_content.addAndMakeVisible (instrumentBox);

        loadButton.setTooltip ("VST3-Plugin als Instrument laden (Standalone)");
        loadButton.onClick = [this] { loadInstrument(); };
        m_content.addAndMakeVisible (loadButton);

        editButton.setTooltip ("Plugin-Editor-Fenster oeffnen/schliessen");
        editButton.onClick = [this]
        {
            auto* inst = processor.instrument();
            if (inst == nullptr || ! inst->hasEditor())
                return;

            if (inst->isEditorOpen())
                inst->hideEditor();
            else
                showInstrumentEditor();
        };
        editButton.setEnabled (false);
        m_content.addAndMakeVisible (editButton);

        startTimerHz (30);
        setWantsKeyboardFocus (true);
    }

    // Bezeichnungsmodus (Decision 83): Listener registrieren und die
    // Anzeige-Labels einmal aufbauen (Default ist Deutsch).
    processor.apvts.addParameterListener ("names.mode", this);
    refreshNameLabels();

    // Auto-Test (nur wenn HEPTACHORD_AUTO_VST gesetzt ist): VST3 laden,
    // Editor oeffnen/schliessen/neu oeffnen, zum internen Synth wechseln
    // und zurueck — fuer automatisierte Tests ohne GUI-Bedienung.
    if (standalone)
    {
        auto requestQuit = []
        {
            if (auto* app = juce::JUCEApplication::getInstance())
                app->quit();
        };

        // Kanal-Diagnose: HEPTACHORD_AUTO_CHANNELS=<VST-Pfad>. Nacheinander
        // wird nur eine Stimme aktiviert und der Audio-Peak gemessen, um zu
        // pruefen, ob das Plugin auf Kanal 2/3/4 (H1/H2/H3) reagiert.
        const auto autoChannels = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_CHANNELS", {});

        if (autoChannels.isNotEmpty() && loadInstrumentFromFile (juce::File (autoChannels)))
        {
            // Auf Wunsch alle Stimmen auf Kanal 1 legen (Single-Modus), um
            // zu pruefen, ob ein Plugin nur Kanal 1 hoert.
            if (juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_CHANNELS_SINGLE", {}).isNotEmpty())
                processor.apvts.getParameter ("output.mode")->setValueNotifyingHost (1.0f);

            if (juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_CHANNELS_EDITOR", {}).isNotEmpty())
                showInstrumentEditor();

            if (auto* vst = dynamic_cast<VstPluginInstrument*> (processor.instrument()))
                autoLog ("CHAN programs=" + juce::String (vst->numPrograms())
                         + " current=" + juce::String (vst->currentProgram())
                         + " name=" + vst->patchName());

            const auto programEnv = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_CHANNELS_PROGRAM", {});
            if (programEnv.isNotEmpty())
                processor.injectProgramChange (programEnv.getIntValue());

            for (std::size_t v = 0; v < 4; ++v)
            {
                const int delay = 800 + static_cast<int> (v) * 2000;

                juce::Timer::callAfterDelay (delay, [this, v]
                {
                    for (const auto& p : kChannelProbes)
                        processor.apvts.getParameter (p.id)->setValueNotifyingHost (
                            p.id == kChannelProbes[v].id ? 1.0f : 0.0f);

                    processor.resetOutputPeak();
                    processor.injectKeyboardNoteOn (60, 100);
                    autoLog ("CHAN probe " + juce::String (kChannelProbes[v].name));
                });

                juce::Timer::callAfterDelay (delay + 1700, [this]
                {
                    autoLog ("CHAN peak=" + juce::String (processor.outputPeak(), 4)
                             + " all=" + juce::String (vstAllChannelPeak(), 4));
                    processor.injectKeyboardNoteOff (60);
                });
            }

            juce::Timer::callAfterDelay (800 + 4 * 2000, [this, requestQuit]
            {
                for (const auto& id : { "thru.enable", "h1.enable", "h2.enable", "h3.enable" })
                    processor.apvts.getParameter (id)->setValueNotifyingHost (1.0f);
                autoLog ("CHAN done");
                requestQuit();
            });

            return;
        }

        // Recorder-Auto-Test: HEPTACHORD_AUTO_RECORDER=<Zielzyklen, 0 = frei>.
        const auto autoRecorder = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_RECORDER", {});

        if (autoRecorder.isNotEmpty())
        {
            const int targetCycles = juce::String (autoRecorder).getIntValue();
            processor.setRecordingTarget (targetCycles > 0 ? targetCycles : 0);

            juce::Timer::callAfterDelay (500, [this]
            {
                processor.startRecording();
                processor.injectKeyboardNoteOn (60, 100);
                autoLog ("AUTO: recorder started");
            });

            juce::Timer::callAfterDelay (5400, [this]
            {
                processor.injectKeyboardNoteOff (60);
            });

            juce::Timer::callAfterDelay (5000, [this]
            {
                processor.stopRecording();
                autoLog ("AUTO: recorder stopped cycle=" + juce::String (processor.recordingCycle())
                         + " per=" + juce::String (processor.recordingStepsInCycle())
                         + " target=" + juce::String (processor.recordingTarget()));
            });

            juce::Timer::callAfterDelay (5500, [this, requestQuit]
            {
                const auto file = debugLogFile().getParentDirectory().getChildFile ("recorder_test.mid");
                file.deleteFile();
                const bool ok = processor.saveRecordingToFile (file);
                autoLog ("AUTO: recorder saved=" + juce::String ((int) ok)
                         + " bytes=" + juce::String ((int) file.getSize()));
                requestQuit();
            });

            return;
        }

        const auto autoVstPath = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_VST", {});

        if (autoVstPath.isNotEmpty())
        {
            juce::Timer::callAfterDelay (1500, [this, autoVstPath]
            {
                auto quitApp = []
                {
                    if (auto* app = juce::JUCEApplication::getInstance())
                        app->quit();
                };

                const bool noActivate = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_NOACTIVATE", {}).isNotEmpty();

                if (noActivate)
                {
                    auto inst = createVstPluginInstrument();
                    auto* vstInst = static_cast<VstPluginInstrument*> (inst.get());

                    if (! vstInst->load (juce::File (autoVstPath), processor.getSampleRate()))
                    {
                        autoLog ("AUTO: load failed");
                        quitApp();
                        return;
                    }

                    g_autoLoadedOnly = std::move (inst);
                    autoLog ("AUTO: loaded (nicht aktiv) name=" + g_autoLoadedOnly->getName());
                }
                else
                {
                    if (! loadInstrumentFromFile (juce::File (autoVstPath)))
                    {
                        const juce::File file (autoVstPath);
                        const auto reason = blockedPluginReason (file);
                        autoLog (reason.isNotEmpty()
                                     ? "AUTO: blocked name=" + file.getFileName()
                                     : juce::String ("AUTO: load failed"));
                        quitApp();
                        return;
                    }
                    autoLog ("AUTO: loaded name=" + processor.instrument()->getName());
                }

                const bool skipEditor = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_NOEDITOR", {}).isNotEmpty();
                const bool noSwitch = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_NOSWITCH", {}).isNotEmpty();
                const bool noNotes = juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_AUTO_NONOTES", {}).isNotEmpty();

                if (! skipEditor)
                {
                    juce::Timer::callAfterDelay (1000, [this]
                    {
                        showInstrumentEditor();
                        autoLog ("AUTO: editor open1=" + juce::String ((int) processor.instrument()->isEditorOpen()));
                    });

                    juce::Timer::callAfterDelay (1500, [this]
                    {
                        processor.instrument()->hideEditor();
                        autoLog ("AUTO: editor hidden=" + juce::String ((int) processor.instrument()->isEditorOpen()));
                    });

                    juce::Timer::callAfterDelay (2000, [this]
                    {
                        showInstrumentEditor();
                        autoLog ("AUTO: editor open2=" + juce::String ((int) processor.instrument()->isEditorOpen()));
                    });
                }

                if (! noSwitch)
                {
                    juce::Timer::callAfterDelay (3000, [this]
                    {
                        onInstrumentSelected (0);
                        autoLog ("AUTO: switched to internal name=" + processor.instrument()->getName());
                    });
                }

                if (! noNotes)
                {
                    juce::Timer::callAfterDelay (3500, [this]
                    {
                        processor.injectKeyboardNoteOn (60, 100);
                        autoLog ("AUTO: note on internal");
                    });
                }

                juce::Timer::callAfterDelay (6000, [this]
                {
                    processor.injectKeyboardNoteOff (60);
                });

                if (! noActivate)
                {
                    if (! noSwitch)
                    {
                        juce::Timer::callAfterDelay (7000, [this]
                        {
                            onInstrumentSelected (1);
                            autoLog ("AUTO: switched back name=" + processor.instrument()->getName());
                        });
                    }

                    if (! noNotes)
                    {
                        juce::Timer::callAfterDelay (7500, [this]
                        {
                            processor.injectKeyboardNoteOn (62, 100);
                            autoLog ("AUTO: note on vst");
                        });
                    }
                }

                juce::Timer::callAfterDelay (10000, [this]
                {
                    processor.injectKeyboardNoteOff (62);
                });

                juce::Timer::callAfterDelay (11000, [this, quitApp]
                {
                    autoLog ("AUTO: done");
                    if (processor.instrument() != nullptr)
                        processor.instrument()->hideEditor();
                    autoLog ("AUTO: editor closed before quit");
                    quitApp();
                });
            });
        }
    }

    setSize (kWindowWidth, kWindowHeight);
}

Editor::~Editor()
{
    processor.apvts.removeParameterListener ("names.mode", this);

    if (standalone)
        for (const auto& entry : heldNotes)
            processor.injectKeyboardNoteOff (entry.second);

    setLookAndFeel (nullptr);
}

juce::Slider& Editor::addKnob (const juce::String& paramId, const juce::String& caption)
{
    auto* slider = sliders.add (new juce::Slider());
    slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 48, 13);
    slider->setPopupDisplayEnabled (false, false, this);
    m_content.addAndMakeVisible (slider);

    sliderAttachments.push_back (
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            processor.apvts, paramId, *slider));

    addTooltipFromTable (*slider, paramId);

    if (caption.isNotEmpty())
        addCaptionAnchor (*slider, caption);

    return *slider;
}

juce::ComboBox& Editor::addChoice (const juce::String& paramId, const juce::String& caption)
{
    auto* box = combos.add (new juce::ComboBox());
    box->setJustificationType (juce::Justification::centredLeft);
    m_content.addAndMakeVisible (box);

    comboAttachments.push_back (
        std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            processor.apvts, paramId, *box));

    addTooltipFromTable (*box, paramId);

    if (caption.isNotEmpty())
        addCaptionAnchor (*box, caption);

    return *box;
}

juce::ToggleButton& Editor::addToggle (const juce::String& paramId, const juce::String& caption)
{
    auto* button = toggles.add (new juce::ToggleButton());
    button->setButtonText (caption);
    m_content.addAndMakeVisible (button);

    buttonAttachments.push_back (
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            processor.apvts, paramId, *button));

    addTooltipFromTable (*button, paramId);

    return *button;
}

void Editor::addTooltipFromTable (juce::SettableTooltipClient& component, const juce::String& paramId)
{
    const int index = params::indexOf (paramId.toRawUTF8());

    if (index < 0)
        return;

    const char* note = params::kParams[static_cast<std::size_t> (index)].note;

    if (note != nullptr && *note != '\0')
        component.setTooltip (juce::String::fromUTF8 (note));
}

void Editor::addCaptionAnchor (juce::Component& anchor, const juce::String& text)
{
    controlCaptions.push_back ({ &anchor, text });
}

void Editor::buildControls()
{
    rootBox = &addChoice ("root", "Grundton");
    scaleBox = &addChoice ("scale", "Skala");
    rateBox = &addChoice ("rate", "Rate");
    for (int i = 0; i < 17; ++i)
        rateBox->addItem (juce::String (params::kChoices2[i]), i + 1);
    rateBox->setSelectedItemIndex (2, juce::dontSendNotification);

    outputBox = &addChoice ("output.mode", "Ausgabe");
    outputBox->addItem ("Multi", 1);
    outputBox->addItem ("Single", 2);
    outputBox->setSelectedItemIndex (0, juce::dontSendNotification);

    directionBox = &addChoice ("direction", "Richtung");
    // ComboBox manuell befuellen (AudioParameterChoice-Attachment populated
    // die Items nicht automatisch).
    for (int i = 0; i < 6; ++i)
        // kChoices3 enthaelt Umlaute ("Vorwärts"/"Rückwärts"): der
        // juce::String-char*-Konstruktor nimmt ASCII an und wuerde UTF-8
        // zu "VorwÃ¤rts" verzerren - daher explizit als UTF-8 dekodieren.
        directionBox->addItem (juce::String::fromUTF8 (params::kChoices3[i]), i + 1);
    directionBox->setSelectedItemIndex (
        static_cast<int> (processor.apvts.getRawParameterValue ("direction")->load ()),
        juce::dontSendNotification);
    swingKnob = &addKnob ("swing", "Swing");
    slackKnob = &addKnob ("slack", "Slack");
    harmVelocityKnob = &addKnob ("harm.velocity", "Vel H1-H3");
    harmSpreadKnob = &addKnob ("harm.spread", "Spread");
    tempoKnob = &addKnob ("tempo", "Tempo");
    latchButton = &addToggle ("latch", "LATCH");

    // Kopfzeile: Bezeichnungsmodus ohne Beschriftung (Decision 83).
    namesBox = &addChoice ("names.mode", "");
    namesBox->setVisible (false);  // aus der Kopfzeile entfernt (redundant)

    thruEnableButton = &addToggle ("thru.enable", "AKTIV");
    thruSnapButton = &addToggle ("thru.snap", "SNAP");
    thruVelocityKnob = &addKnob ("thru.velocity", "");
    thruChannelKnob = &addKnob ("thru.channel", "");

    for (int voice = 0; voice < 3; ++voice)
    {
        auto& row = voices[static_cast<std::size_t> (voice)];

        row.enable = &addToggle (voiceId (voice, "enable"), "AKTIV");
        row.degree = &addKnob (voiceId (voice, "degree"), "");
        row.octave = &addKnob (voiceId (voice, "octave"), "");
        row.velocity = &addKnob (voiceId (voice, "velocity"), "");
        row.follow = &addToggle (voiceId (voice, "follow"), "FOLGT");
        row.gate = &addKnob (voiceId (voice, "gate"), "");
        row.channel = &addKnob (voiceId (voice, "channel"), "");
    }

    const char* maskNames[4] = { "THR", "H1", "H2", "H3" };

    for (int index = 0; index < 8; ++index)
    {
        auto& column = steps[static_cast<std::size_t> (index)];

        column.active = &addToggle (stepId (index, "active"), "AN");
        column.mode = &addChoice (stepId (index, "mode"), "");

        // Step-Modus befuellen: der ComboBoxParameterAttachment erzeugt keine
        // Items, ohne sie waere Play/Hold/Rest/Ratchet nicht waehlbar.
        for (int i = 0; i < 4; ++i)
            column.mode->addItem (juce::String (params::kChoices39[i]), i + 1);
        column.mode->setSelectedItemIndex (parameterChoiceIndex (stepId (index, "mode")),
                                           juce::dontSendNotification);
        column.offset = &addKnob (stepId (index, "offset"), "Offset");
        column.velocity = &addKnob (stepId (index, "velocity"), "Velocity");
        column.probability = &addKnob (stepId (index, "probability"), "Wahrsch.");
        column.ratchet = &addKnob (stepId (index, "ratchet"), "Ratchet");

        for (int voice = 0; voice < 4; ++voice)
        {
            const char* suffix = voice == 0 ? "v1" : voice == 1 ? "v2" : voice == 2 ? "v3" : "v4";
            column.mask[static_cast<std::size_t> (voice)] =
                &addToggle (stepId (index, suffix), maskNames[voice]);
        }
    }
}

bool Editor::keyPressed (const juce::KeyPress& key)
{
    if (standalone)
    {
        const int code = key.getKeyCode();
        const auto action = mapKey (code, keyboardOctave);

        // Wiederholte Key-Down-Events beim Halten einer Taste ignorieren.
        if (action.kind != KeyAction::Kind::none && pressedKeys.find (code) == pressedKeys.end())
        {
            pressedKeys.insert (code);

            switch (action.kind)
            {
                case KeyAction::Kind::note:
                    heldNotes[code] = action.note;
                    processor.injectKeyboardNoteOn (action.note, 100);
                    return true;

                case KeyAction::Kind::octaveDown:
                    keyboardOctave = juce::jmax (kMinOctave, keyboardOctave - 1);
                    return true;

                case KeyAction::Kind::octaveUp:
                    keyboardOctave = juce::jmin (kMaxOctave, keyboardOctave + 1);
                    return true;

                case KeyAction::Kind::transport:
                    processor.toggleStandaloneTransport();
                    updateTransportButton();
                    return true;

                case KeyAction::Kind::none:
                    break;
            }
        }
    }

    return juce::AudioProcessorEditor::keyPressed (key);
}

bool Editor::keyStateChanged (bool isKeyDown)
{
    if (! standalone || isKeyDown)
        return juce::AudioProcessorEditor::keyStateChanged (isKeyDown);

    // Beim Loslassen kann juce nicht sagen, welche Taste es war; daher alle
    // gehaltenen Tasten pruefen, ob sie physisch noch gedrueckt sind.
    bool used = false;

    for (auto it = pressedKeys.begin(); it != pressedKeys.end();)
    {
        const int code = *it;

        if (juce::KeyPress::isKeyCurrentlyDown (code))
        {
            ++it;
            continue;
        }

        if (const auto found = heldNotes.find (code); found != heldNotes.end())
        {
            processor.injectKeyboardNoteOff (found->second);
            heldNotes.erase (found);
        }

        it = pressedKeys.erase (it);
        used = true;
    }

    return used;
}

void Editor::focusLost (FocusChangeType)
{
    if (! standalone)
        return;

    for (const auto& entry : heldNotes)
        processor.injectKeyboardNoteOff (entry.second);

    heldNotes.clear();
    pressedKeys.clear();
}

void Editor::timerCallback()
{
    if (! standalone)
        return;

    const int current = processor.currentStepIndex();

    if (current != m_highlightedStep)
    {
        m_highlightedStep = current;

        HeptachordLookAndFeel::setCurrentStepActiveButton (
            (current >= 0 && current < 8) ? steps[static_cast<std::size_t> (current)].active : nullptr);

        m_content.repaint();
    }

    if (standalone)
    {
        updateRecorderButtons();
        updateRecordingStatus();

        // Rueckmeldung am EDITOR-Knopf: offenes Plugin-Fenster = markiert,
        // und der Knopf schliesst es dann wieder.
        auto* inst = processor.instrument();
        const bool editorOpen = inst != nullptr && inst->isEditorOpen();
        const juce::String text = editorOpen ? "EDITOR ●" : "EDITOR";

        if (editButton.getButtonText() != text)
        {
            editButton.setButtonText (text);
            editButton.setColour (juce::TextButton::buttonColourId,
                editorOpen ? HeptachordLookAndFeel::accent()
                           : HeptachordLookAndFeel::panelRaised());
        }
    }
}

void Editor::updateTransportButton()
{
    if (! standalone)
        return;

    const bool playing = processor.isStandalonePlaying();
    transportButton.setButtonText (playing ? "STOP" : "START");
    transportButton.setToggleState (playing, juce::dontSendNotification);
}

void Editor::applySelectedPreset()
{
    // itemId 0 ist der deaktivierte Platzhalter; Preset-Eintraege laufen ab 1.
    const int id = presetBox->getSelectedId();

    if (id < 1 || id > static_cast<int> (presetItemTargets.size()))
        return;

    const int presetIndex = presetItemTargets[static_cast<std::size_t> (id - 1)];
    applyPreset (factoryPresets[static_cast<std::size_t> (presetIndex)]);
}

void Editor::applyPreset (const Preset& preset)
{
    const auto normalized = preset.normalizedValues();

    for (int i = 0; i < params::kNumParameters; ++i)
    {
        if (i == params::id_reset) // Trigger wird nicht gespeichert (Nr. 67).
            continue;

        if (i == params::id_names_mode) // Anzeige-Modus bleibt erhalten (Decision 83).
            continue;

        if (i == params::id_root) // Grundton ist eine globale Wahl (Decision 119).
            continue;

        const auto& p = params::kParams[static_cast<std::size_t> (i)];
        auto* parameter = processor.apvts.getParameter (p.id);

        if (parameter == nullptr)
            continue;

        parameter->setValueNotifyingHost (normalized[static_cast<std::size_t> (i)]);
    }

    // Preset-Wechsel beendet klingende Noten sofort (Spezifikation 8.2/8.3).
    processor.notifyPresetChanged();
}

void Editor::loadInstrument()
{
    // Startordner: zuletzt genutzt, sonst der systemweite VST3-Standardpfad,
    // falls der nicht existiert der Desktop. Der Dialog erlaubt weiterhin,
    // ueberallhin zu navigieren.
    juce::File vst3Folder = rememberedVst3Folder();

    if (! vst3Folder.isDirectory())
    {
        vst3Folder = juce::File ("C:/Program Files/Common Files/VST3");

        if (! vst3Folder.isDirectory())
            vst3Folder = juce::File::getSpecialLocation (juce::File::userDesktopDirectory);
    }

    instrumentFileChooser = std::make_unique<juce::FileChooser> (
        "VST3-Plugin als Instrument laden",
        vst3Folder,
        "*.vst3");

    instrumentFileChooser->launchAsync (
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& chooser)
        {
            auto file = chooser.getResult();
            if (file == juce::File {})
                return;

            if (loadInstrumentFromFile (file))
            {
                rememberVst3Folder (file.getParentDirectory());
            }
            else
            {
                const auto reason = blockedPluginReason (file);

                juce::NativeMessageBox::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon, "Heptachord",
                    reason.isNotEmpty()
                        ? reason
                        : juce::String ("Das VST3-Plugin konnte nicht geladen werden."),
                    this);
            }
        });
}

bool Editor::loadInstrumentFromFile (const juce::File& file)
{
    auto inst = createVstPluginInstrument();
    auto* vstInst = static_cast<VstPluginInstrument*> (inst.get());

    if (! vstInst->load (file, processor.getSampleRate()))
        return false;

    processor.setInstrument (std::move (inst));

    // Eintrag in der ComboBox: schon vorhanden? Dann nur auswaehlen,
    // sonst neuen Eintrag anhaengen (Box-Index = Datei-Index + 1).
    int fileIndex = m_instrumentFiles.indexOf (file);
    if (fileIndex < 0)
    {
        m_instrumentFiles.add (file);
        fileIndex = m_instrumentFiles.size() - 1;
        instrumentBox->addItem (processor.instrument()->getName(),
                                instrumentBox->getNumItems() + 1);
    }

    instrumentBox->setSelectedItemIndex (fileIndex + 1, juce::dontSendNotification);
    editButton.setEnabled (processor.instrument()->hasEditor());
    return true;
}

void Editor::onInstrumentSelected (int boxIndex)
{
    if (boxIndex < 0)
        return;

    // 0 = interner Synth.
    if (boxIndex == 0)
    {
        processor.setInstrument (createTestSynthInstrument());
        editButton.setEnabled (false);
        return;
    }

    const int fileIndex = boxIndex - 1;
    if (fileIndex < 0 || fileIndex >= m_instrumentFiles.size())
        return;

    const juce::File file = m_instrumentFiles[fileIndex];

    if (loadInstrumentFromFile (file))
        return;

    // Laden fehlgeschlagen: zurueck auf den internen Synth.
    instrumentBox->setSelectedItemIndex (0, juce::dontSendNotification);
    processor.setInstrument (createTestSynthInstrument());
    editButton.setEnabled (false);

    const auto reason = blockedPluginReason (file);
    juce::NativeMessageBox::showMessageBoxAsync (
        juce::MessageBoxIconType::WarningIcon, "Heptachord",
        reason.isNotEmpty()
            ? reason
            : juce::String ("Das VST3-Plugin konnte nicht geladen werden."),
        this);
}

void Editor::showInstrumentEditor()
{
    if (processor.instrument() == nullptr)
        return;

    auto* inst = processor.instrument();
    if (! inst->hasEditor())
        return;

    inst->showEditor (this);
}

void Editor::updateRecorderButtons()
{
    const bool recording = processor.isRecording();
    const bool armed = processor.isRecordingArmed();
    const bool playing = processor.isPlaying();
    const bool hasRec = processor.hasRecording();

    recButton.setButtonText (recording ? "REC ●" : armed ? "REC …" : "REC");
    playButton.setButtonText (playing ? "PLAY ▶" : "PLAY");

    // Farbliche Rueckmeldung: REC rot bei Aufnahme, PLAY gruen bei Wiedergabe.
    recButton.setColour (juce::TextButton::buttonColourId,
        recording || armed ? juce::Colour (0xffcc3333) : HeptachordLookAndFeel::panelRaised());
    recButton.setColour (juce::TextButton::buttonOnColourId,
        recording || armed ? juce::Colour (0xffcc3333) : HeptachordLookAndFeel::accent());
    playButton.setColour (juce::TextButton::buttonColourId,
        playing ? juce::Colour (0xff33aa55) : HeptachordLookAndFeel::panelRaised());
    playButton.setColour (juce::TextButton::buttonOnColourId,
        playing ? juce::Colour (0xff33aa55) : HeptachordLookAndFeel::accent());

    recButton.setEnabled (! playing);
    playButton.setEnabled (hasRec && ! recording && ! armed);
    stopButton.setEnabled (true);  // immer verfuegbar: stoppt auch den Transport
    clearButton.setEnabled (hasRec || recording || armed);
    saveRecordingButton.setEnabled (hasRec);
    dragRecButton.setEnabled (hasRec);

    recButton.repaint();
    playButton.repaint();
    stopButton.repaint();
    clearButton.repaint();
    saveRecordingButton.repaint();
}

void Editor::updateRecordingStatus()
{
    if (! standalone)
        return;

    juce::String text;

    if (processor.isRecording() || processor.hasRecording())
    {
        const int cycle = processor.recordingCycle();
        const int step = processor.recordingStep();
        const int per = processor.recordingStepsInCycle();
        const int target = processor.recordingTarget();

        if (cycle > 0 && per > 0)
        {
            // Am Zielpunkt ist der naechste Zyklus gerade begonnen; die
            // Anzeige bleibt beim erreichten Ziel statt "3/2" zu zeigen.
            // Das Praefix sagt, dass es um die Live-Aufnahme geht - der
            // Zyklus-Export rendert dagegen aus dem Step-Plan (Entscheidung 128).
            const int shown = target > 0 ? juce::jmin (cycle, target) : cycle;
            text = "AUFNAHME " + juce::String (shown);
            if (target > 0)
                text += "/" + juce::String (target);
            text += " · Step " + juce::String (step) + "/" + juce::String (per);
        }
    }
    else if (processor.isRecordingArmed())
    {
        text = "AUFNAHME bereit …";
    }

    recordingStatusLabel.setText (text, juce::dontSendNotification);
}

void Editor::saveRecording()
{
    if (! processor.hasRecording())
        return;

    fileChooser = std::make_unique<juce::FileChooser> (
        "Aufnahme speichern",
        juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
            .getChildFile (MidiExport::suggestedRecordingFileName (processor.exportOptions())),
        "*.mid");

    fileChooser->launchAsync (
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& chooser)
        {
            auto file = chooser.getResult();
            if (file == juce::File {})
                return;

            if (! file.hasFileExtension (".mid"))
                file = file.withFileExtension (".mid");

            if (! processor.saveRecordingToFile (file))
                juce::NativeMessageBox::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon, "Heptachord",
                    "Die Aufnahme konnte nicht gespeichert werden.", this);
        });
}

void Editor::exportNotes()
{
    const auto options = processor.exportOptions();

    // Ein Speichern-Dialog fuer beide Dateien: die gewaehlte Basis ergibt
    // <basis>.mid und <basis>.txt (NOTEN = MIDI + Text).
    const juce::String suggested =
        juce::File (MidiExport::suggestedFileName (options)).getFileNameWithoutExtension() + ".txt";

    fileChooser = std::make_unique<juce::FileChooser> (
        "Notenfolge als MIDI und Text speichern",
        juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
            .getChildFile (suggested),
        "*.txt");

    fileChooser->launchAsync (
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, options] (const juce::FileChooser& chooser)
        {
            const auto file = chooser.getResult();
            if (file == juce::File {})
                return;

            const juce::File folder = file.getParentDirectory();
            const juce::String base = file.getFileNameWithoutExtension();
            const juce::File midiFile = folder.getChildFile (base + ".mid");
            const juce::File txtFile = folder.getChildFile (base + ".txt");

            if (! MidiExport::saveToFile (midiFile, options))
            {
                juce::NativeMessageBox::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon, "Heptachord",
                    "Die MIDI-Datei konnte nicht gespeichert werden.", this);
                return;
            }

            const auto notes = midirender::renderCycle (options);

            juce::String csv;
            csv += "# Heptachord - Noten-Export\n";
            csv += "# BPM: " + juce::String (options.bpm, 1) + ", Rate: "
                 + juce::String (options.settings.rate, 3) + ", Seed: 1\n";
            csv += "Step,Tick,Channel,Pitch,Velocity,Event\n";

            for (const auto& note : notes)
            {
                csv += juce::String (note.step) + ","
                     + juce::String (note.tick) + ","
                     + juce::String (note.channel) + ","
                     + juce::String (note.pitch) + ","
                     + juce::String (note.velocity) + ","
                     + juce::String (note.noteOn ? "On" : "Off") + "\n";
            }

            if (! txtFile.replaceWithText (csv))
            {
                juce::NativeMessageBox::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon, "Heptachord",
                    "Die Text-Datei konnte nicht gespeichert werden.", this);
                return;
            }

            lastExportedFile = midiFile;
        });
}

void Editor::exportWav()
{
    const auto options = processor.exportOptions();

    fileChooser = std::make_unique<juce::FileChooser> (
        "WAV-Zyklus speichern",
        juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
            .getChildFile (AudioExport::suggestedFileName (options)),
        "*.wav");

    fileChooser->launchAsync (
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, options] (const juce::FileChooser& chooser)
        {
            auto file = chooser.getResult();
            if (file == juce::File {})
                return;

            if (file.getFileExtension().isEmpty())
                file = file.withFileExtension ("wav");

            lastExportedFile = file;

            if (! AudioExport::saveWavFile (file, options))
                juce::NativeMessageBox::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon, "Heptachord",
                    "Die WAV-Datei konnte nicht gespeichert werden.", this);
        });
}

void Editor::exportMidi()
{
    const auto options = processor.exportOptions();
    // FileChooser muss als Member leben, bis der Callback zurueckkommt.
    fileChooser = std::make_unique<juce::FileChooser> (
        "MIDI-Zyklus speichern",
        juce::File::getSpecialLocation (juce::File::userDesktopDirectory)
            .getChildFile (MidiExport::suggestedFileName (options)),
        "*.mid;*.midi");

    fileChooser->launchAsync (
        juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, options] (const juce::FileChooser& chooser)
        {
            auto file = chooser.getResult();
            if (file == juce::File {})
                return;

            if (file.getFileExtension().isEmpty())
                file = file.withFileExtension ("mid");

            lastExportedFile = file;

            if (! MidiExport::saveToFile (file, options))
                juce::NativeMessageBox::showMessageBoxAsync (
                    juce::MessageBoxIconType::WarningIcon, "Heptachord",
                    "Die MIDI-Datei konnte nicht gespeichert werden.", this);
        });
}

Editor::DragInstrument Editor::dragInstrument() const
{
    auto* inst = processor.instrument();

    if (dynamic_cast<VstPluginInstrument*> (inst) == nullptr)
        return {};  // interner Synth: keine Plugin-Info im Namen

    return { inst->getName(), inst->patchName() };
}

void Editor::dragMidi()
{
    // Temporaere Datei schreiben, dann den nativen Drag-Vorgang starten.
    // juce::Component::startDragging muss aus einem Maus-Event kommen: der
    // Knopf ist ein Toggle, der onClick dreht - wir starten den Drag hier
    // ueber das Quell-Component und den letzten Mausdruck.
    const auto info = dragInstrument();
    const auto file = MidiExport::writeTempFile (processor.exportOptions(),
                                                 info.name, info.patch);

    if (! file.existsAsFile())
        return;

    lastExportedFile = file;

    juce::Array<juce::var> files;
    files.add (file.getFullPathName());

    // Der Editor ist selbst der DragAndDropContainer (siehe Header).
    startDragging (juce::var (files), &dragButton);
}

void Editor::dragRecording()
{
    if (! processor.hasRecording())
        return;

    // Die komplette Aufnahme in eine temporaere Datei schreiben und ziehen.
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("Heptachord");
    dir.createDirectory();

    const auto info = dragInstrument();
    const auto file = dir.getChildFile (MidiExport::withInstrumentInfo (
        MidiExport::suggestedRecordingFileName (processor.exportOptions()),
        info.name, info.patch));

    if (! processor.saveRecordingToFile (file))
        return;

    lastExportedFile = file;

    juce::Array<juce::var> files;
    files.add (file.getFullPathName());
    startDragging (juce::var (files), &dragRecButton);
}

int Editor::currentNameMode() const
{
    auto* parameter = processor.apvts.getParameter ("names.mode");

    if (parameter == nullptr)
        return notenames::kNameModeDeutsch;

    return juce::roundToInt (parameter->convertFrom0to1 (parameter->getValue()));
}

int Editor::parameterChoiceIndex (const juce::String& parameterId) const
{
    auto* parameter = processor.apvts.getParameter (parameterId);

    if (parameter == nullptr)
        return 0;

    return juce::roundToInt (parameter->convertFrom0to1 (parameter->getValue()));
}

juce::String Editor::presetDisplayName (const Preset& preset) const
{
    // Zusatz-Presets aus anderen Quellen tragen einen eigenen, vom Autor
    // vergebenen Namen und behalten diesen bei.
    if (! preset.getSourceFileName().startsWith ("heptachord_"))
        return preset.getName();

    // Factory-Presets: Nur die Skala (der Charakter) wird angezeigt — der
    // Grundton ist eine globale Wahl und kein Preset-Merkmal (Decision 119).
    // Der Label-Text folgt dem Bezeichnungsmodus.
    const auto& values = preset.getValues();
    const int scale = static_cast<int> (values[static_cast<std::size_t> (params::id_scale)]);
    const int mode = currentNameMode();

    return juce::String (notenames::scaleDisplayLabel (scale, mode));
}

void Editor::rebuildPresetItems()
{
    const int previousId = presetBox->getSelectedId();
    presetBox->clear (juce::dontSendNotification);
    presetItemTargets.clear();

    // Factory-Presets: pro Skala nur den ersten Eintrag (Root = C) zeigen;
    // die 12 Grundtoene sind charaktergleich, und der Grundton wird global
    // gewaehlt. Zusatz-Presets (nicht heptachord_*) laufen vollstaendig mit.
    std::vector<int> seenScales;
    for (std::size_t i = 0; i < factoryPresets.size(); ++i)
    {
        const auto& preset = factoryPresets[i];

        if (preset.getSourceFileName().startsWith ("heptachord_"))
        {
            const int scale = static_cast<int> (preset.getValues()[static_cast<std::size_t> (params::id_scale)]);
            if (std::find (seenScales.begin(), seenScales.end(), scale) != seenScales.end())
                continue;
            seenScales.push_back (scale);
        }

        presetItemTargets.push_back (static_cast<int> (i));
        presetBox->addItem (presetDisplayName (preset),
                            static_cast<int> (presetItemTargets.size()));
    }

    presetBox->setSelectedId (previousId, juce::dontSendNotification);
}

void Editor::refreshNameLabels()
{
    const int mode = currentNameMode();

    refreshChoiceItems (rootBox, notenames::kNumRoots, [mode] (int i)
                        { return juce::String (notenames::rootDisplayLabel (i, mode)); },
                        parameterChoiceIndex ("root"));

    refreshChoiceItems (scaleBox, notenames::kNumScales, [mode] (int i)
                        { return juce::String (notenames::scaleDisplayLabel (i, mode)); },
                        parameterChoiceIndex ("scale"));

    rebuildPresetItems();
}

void Editor::parameterChanged (const juce::String& parameterID, float /*newValue*/)
{
    const bool nameModeChanged = (parameterID == "names.mode");

    // Kann aus jedem Thread kommen (Host-Automation); UI-Aenderung auf den
    // Message-Thread umleiten, SafePointer gegen geschlossenes Fenster.
    juce::Component::SafePointer<Editor> safeThis { this };
    juce::MessageManager::callAsync ([safeThis, nameModeChanged]
    {
        if (safeThis == nullptr)
            return;

        if (nameModeChanged)
            safeThis->refreshNameLabels();

        // Die Noten- und Piano-Roll-Anzeige (Features 2/3) haengen an vielen
        // Parametern (Grad, Oktave, Offset, Maske, Skala, Grundton, ...).
        safeThis->m_content.repaint();
    });
}

void Editor::paint (juce::Graphics&)
{
    // Der Inhalt zeichnet im ContentComponent (dort wirkt der Zoom-Transform).
}

void Editor::paintOverChildren (juce::Graphics&)
{
}

void Editor::paintPianoRoll (juce::Graphics& g)
{
    if (m_pianoRollArea.isEmpty())
        return;

    auto area = m_pianoRollArea.reduced (2, 0);

    // Titelzeile.
    auto titleArea = area.removeFromTop (12);
    g.setColour (HeptachordLookAndFeel::muted());
    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
    g.drawText ("PIANO-ROLL (aufsteigende Tasten)", titleArea,
                juce::Justification::centredLeft);

    auto keysArea = area;
    if (keysArea.isEmpty())
        return;

    const auto settings = currentEngineSettings();
    const int inputNote = (processor.lastInputNote() > 0) ? processor.lastInputNote() : 60;
    const auto range = keyboardKeyRange (notedisplay::pianoRollRange (settings, inputNote),
                                         inputNote, keysArea.getWidth());

    // Aktive Tasten des laufenden Steps (Hervorhebung).
    std::array<bool, 128> activeKeys {};
    activeKeys.fill (false);
    if (m_highlightedStep >= 0 && m_highlightedStep < kNumSteps)
    {
        const auto voices = notedisplay::stepVoices (settings, m_highlightedStep, inputNote);
        for (int v = 0; v < kNumVoices; ++v)
            if (voices.active[static_cast<std::size_t> (v)])
                activeKeys[static_cast<std::size_t> (voices.pitches[static_cast<std::size_t> (v)])] = true;
    }

    const int count = range.highest - range.lowest + 1;
    if (count <= 0 || keysArea.getWidth() <= 0 || keysArea.getHeight() <= 0)
        return;

    const auto isBlack = [] (int pitch)
    {
        const int pc = pitch % 12;
        return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
    };

    int whiteCount = 0;
    for (int pitch = range.lowest; pitch <= range.highest; ++pitch)
        if (! isBlack (pitch))
            ++whiteCount;
    if (whiteCount <= 0)
        return;

    const float whiteWidth = static_cast<float> (keysArea.getWidth()) / static_cast<float> (whiteCount);
    const int nameMode = currentNameMode();

    const auto whiteKeysBefore = [&] (int pitch)
    {
        int n = 0;
        for (int p = range.lowest; p < pitch; ++p)
            if (! isBlack (p))
                ++n;
        return n;
    };

    // Klaviatur-Optik (Entscheidung 123): helle weisse Tasten mit vertikalem
    // Verlauf, dunkle schwarze Tasten mit hartem Schatten nach rechts/unten und
    // heller Glanzkante oben. Aktive Tasten sind gelb und 2 px eingesenkt.
    // Proportionen: schwarz 58 % Breite / 62 % Hoehe der weissen Taste, 1 px Fuge.
    const juce::Colour whiteTop = HeptachordLookAndFeel::text();
    const juce::Colour whiteBottom = whiteTop.darker (0.20f);
    const juce::Colour blackTop = HeptachordLookAndFeel::panelRaised().darker (0.30f);
    const juce::Colour blackBottom = HeptachordLookAndFeel::background().darker (0.45f);
    const juce::Colour activeTop = HeptachordLookAndFeel::highlightYellow();
    const juce::Colour activeBottom = activeTop.darker (0.28f);
    const juce::Colour keyEdge = HeptachordLookAndFeel::background().darker (0.30f);

    const auto drawKey = [&] (int pitch, juce::Rectangle<int> bounds, bool black)
    {
        const bool isActive = activeKeys[static_cast<std::size_t> (pitch)];
        const int pc = pitch % 12;

        auto body = bounds.toFloat();
        if (isActive)
            body = body.withHeight (body.getHeight() - 2.0f).translated (0.0f, 2.0f);

        if (black)
        {
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.fillRect (body.translated (2.0f, 2.0f).reduced (0.5f));
        }

        // JUCE 9.0.5 hat keinen LinearGradient - zweifarbiger vertikaler
        // Verlauf als ColourGradient (isRadial = false).
        const juce::Colour topColour = isActive ? activeTop : (black ? blackTop : whiteTop);
        const juce::Colour bottomColour = isActive ? activeBottom : (black ? blackBottom : whiteBottom);
        const juce::ColourGradient shade (
            topColour, body.getX(), body.getY(),
            bottomColour, body.getX(), body.getBottom(),
            false);

        g.setGradientFill (shade);
        g.fillRect (body.reduced (0.5f));

        g.setColour (keyEdge);
        g.drawRect (body.reduced (0.5f), 1);

        if (black)
        {
            g.setColour (juce::Colours::white.withAlpha (isActive ? 0.35f : 0.14f));
            g.drawHorizontalLine (static_cast<int> (body.getY()) + 1,
                                  body.getX() + 1.0f, body.getRight() - 1.0f);
        }
        else if (pc == 0)
        {
            // Duenne Oktavgrenze zu Beginn jeder Oktave (Entscheidung 123).
            g.setColour (HeptachordLookAndFeel::muted().withAlpha (0.6f));
            g.drawVerticalLine (static_cast<int> (body.getX()),
                                body.getY(), body.getBottom());
        }

        // Schriftfarbe folgt der Tastenfarbe (Entscheidung 123): dunkel auf
        // weissen, hell auf schwarzen Tasten; schwarze mit 7 pt.
        g.setColour (isActive ? HeptachordLookAndFeel::background()
                              : black ? HeptachordLookAndFeel::text()
                                      : HeptachordLookAndFeel::background().darker (0.15f));

        // C traegt die Oktavnummer (C4), die uebrigen Tasten nur den Tonnamen.
        const juce::String label = pc == 0
            ? juce::String (notenames::noteToken (pitch, nameMode))
            : juce::String (notenames::rootDisplayLabel (pc, nameMode));

        g.setFont (pc == 0 ? juce::FontOptions (black ? 7.0f : 8.0f, juce::Font::bold)
                           : juce::FontOptions (black ? 7.0f : 8.0f));

        const juce::Rectangle<int> labelArea = black
            ? body.toNearestInt()
            : body.toNearestInt().withHeight (15).withY (body.toNearestInt().getBottom() - 16);
        g.drawText (label, labelArea, juce::Justification::centred);
    };

    // Erst die weissen Tasten in voller Breite, dann die schmalen,
    // erhoehten schwarzen Tasten ueber den Grenzen (Entscheidung 116).
    for (int pitch = range.lowest; pitch <= range.highest; ++pitch)
    {
        if (isBlack (pitch))
            continue;

        const int wi = whiteKeysBefore (pitch);
        const int x0 = keysArea.getX() + static_cast<int> (std::round (wi * whiteWidth));
        const int x1 = keysArea.getX() + static_cast<int> (std::round ((wi + 1) * whiteWidth));
        drawKey (pitch, { x0, keysArea.getY(), x1 - x0, keysArea.getHeight() }, false);
    }

    const int blackWidth = std::max (6, static_cast<int> (std::round (whiteWidth * 0.58)));
    const int blackHeight = keysArea.getHeight() * 62 / 100;
    for (int pitch = range.lowest; pitch <= range.highest; ++pitch)
    {
        if (! isBlack (pitch))
            continue;

        const int boundary = keysArea.getX()
                           + static_cast<int> (std::round (whiteKeysBefore (pitch) * whiteWidth));
        drawKey (pitch, { boundary - blackWidth / 2, keysArea.getY(),
                          blackWidth, blackHeight }, true);
    }
}

EngineSettings Editor::currentEngineSettings() const
{
    ParameterValues values = defaultParameterValues();
    for (int i = 0; i < params::kNumParameters; ++i)
        if (auto* p = processor.apvts.getRawParameterValue (params::kParams[i].id))
            values[static_cast<std::size_t> (i)] = p->load();
    return settingsFromValues (values);
}

void Editor::paintContentOver (juce::Graphics& g)
{
    if (standalone && m_highlightedStep >= 0 && m_highlightedStep < 8)
    {
        auto* btn = steps[static_cast<std::size_t> (m_highlightedStep)].active;
        if (btn != nullptr)
        {
            auto b = btn->getBounds().toFloat();
            g.setColour (HeptachordLookAndFeel::highlightYellow());
            g.fillRoundedRectangle (b.reduced (1.0f), 3.5f);
            g.setColour (HeptachordLookAndFeel::highlightYellow());
            g.drawRoundedRectangle (b.reduced (1.0f), 3.5f, 1.0f);
            g.setColour (HeptachordLookAndFeel::background());
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (btn->getButtonText(), b.reduced (1.0f), juce::Justification::centred);
        }
    }
}

void Editor::paintContent (juce::Graphics& g)
{
    // Step-Highlight (gelb): Active-Toggle des aktuellen Steps registrieren.
    {
        juce::ToggleButton* current = nullptr;
        if (standalone && m_highlightedStep >= 0 && m_highlightedStep < 8)
            current = steps[static_cast<std::size_t> (m_highlightedStep)].active;
        HeptachordLookAndFeel::setCurrentStepActiveButton (current);
    }

    g.fillAll (HeptachordLookAndFeel::background());

    // Kopfzeile
    {
        auto area = headerArea;

        g.setColour (HeptachordLookAndFeel::text());
        g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        g.drawText ("HEPTACHORD", area.removeFromTop (26), juce::Justification::centredLeft);

        g.setColour (HeptachordLookAndFeel::muted());
        g.setFont (juce::FontOptions (11.0f));
        juce::String subtitle = juce::String (params::kNumParameters) + " Parameter";

        if (standalone)
        {
            subtitle += "  |  Tastatur A-K, Y/Z Oktave, Leertaste Start/Stop";

            if (processor.clockActive())
                subtitle += "  |  Clock: " + juce::String (processor.clockBpm(), 0) + " BPM (MIDI)";
            else
                subtitle += "  |  Clock: intern 120 BPM";
        }

        g.drawText (subtitle, area.removeFromTop (14), juce::Justification::centredLeft);
    }

    const auto panel = [&g] (juce::Rectangle<int> area, const juce::String& title)
    {
        const auto bounds = area.toFloat();

        g.setColour (HeptachordLookAndFeel::panel());
        g.fillRoundedRectangle (bounds, 6.0f);

        g.setColour (HeptachordLookAndFeel::line());
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

        g.setColour (HeptachordLookAndFeel::muted());
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (title,
                    area.reduced (kPanelPadding, 3).removeFromTop (kZoneTitleHeight),
                    juce::Justification::centredLeft);
    };

    panel (globalArea, "GLOBAL");
    panel (voicesArea, "STIMMEN");
    panel (stepsArea, "STEPS");

    // Trennlinie zwischen Zyklus-Export und Live-Aufnahme (Entscheidung 128).
    if (! m_groupSeparator.isEmpty())
    {
        g.setColour (HeptachordLookAndFeel::line());
        g.drawVerticalLine (m_groupSeparator.getCentreX(),
                            static_cast<float> (m_groupSeparator.getY()),
                            static_cast<float> (m_groupSeparator.getBottom()));
    }

    // Step-Highlight: gefuellter Hintergrund der aktiven Spalte + Playhead (Standalone).
    if (standalone && m_highlightedStep >= 0 && m_highlightedStep < 8)
    {
        const auto& col = m_stepColumnAreas[static_cast<std::size_t> (m_highlightedStep)];

        g.setColour (HeptachordLookAndFeel::panelRaised());
        g.fillRect (col.toFloat());

        g.setColour (HeptachordLookAndFeel::accent());
        g.fillRect (col.getX(), col.getY(), 3, col.getHeight());

        juce::Path playhead;
        const int cx = col.getX() + col.getWidth() / 2;
        const int cy = col.getY() - 8;
        playhead.addTriangle (cx - 5, cy + 5, cx + 5, cy + 5, cx, cy - 5);
        g.fillPath (playhead);
    }

    g.setFont (juce::FontOptions (10.0f));

    for (const auto& caption : staticCaptions)
    {
        g.setColour (HeptachordLookAndFeel::muted());
        g.drawText (caption.text, caption.area, juce::Justification::centredLeft);
    }

    // Feature 2: Notenzeile je Step-Spalte (Thru, H1, H2, H3).
    {
        const auto settings = currentEngineSettings();
        const int inputNote = (processor.lastInputNote() > 0) ? processor.lastInputNote() : 60;
        const int mode = currentNameMode();
        const int currentStep = m_highlightedStep;

        for (int stepIndex = 0; stepIndex < kNumSteps; ++stepIndex)
        {
            const auto stepVoicesResult = notedisplay::stepVoices (settings, stepIndex, inputNote);
            const bool highlighted = (stepIndex == currentStep);

            for (int voice = 0; voice < kNumVoices; ++voice)
            {
                const auto& area = m_noteRowAreas[static_cast<std::size_t> (stepIndex)]
                                       [static_cast<std::size_t> (voice)];
                if (area.isEmpty())
                    continue;

                const bool active = stepVoicesResult.active[static_cast<std::size_t> (voice)];
                juce::String token = juce::String (u8"–");
                if (active)
                    token = juce::String (notenames::noteToken (
                        stepVoicesResult.pitches[static_cast<std::size_t> (voice)], mode));

                // Kleiner Stimmen-Marker links, damit die vier Zeilen eindeutig
                // zugeordnet bleiben (Thru/H1/H2/H3).
                const char* markers[kNumVoices] = { "T", "H1", "H2", "H3" };
                const int markerWidth = 18;
                auto markerArea = area.withWidth (markerWidth);
                auto tokenArea = area.withTrimmedLeft (markerWidth + 2);

                g.setColour (HeptachordLookAndFeel::muted());
                g.setFont (juce::FontOptions (8.0f));
                g.drawText (markers[voice], markerArea, juce::Justification::centredLeft);

                if (highlighted)
                    g.setColour (HeptachordLookAndFeel::highlightYellow());
                else
                    g.setColour (active ? HeptachordLookAndFeel::text()
                                        : HeptachordLookAndFeel::muted());
                g.setFont (juce::FontOptions (9.0f));
                g.drawText (token, tokenArea, juce::Justification::centredLeft);
            }
        }
    }

    paintPianoRoll (g);

    // Kleiner Akzent unter dem Titel.
    g.setColour (HeptachordLookAndFeel::accent());
    g.fillRect (headerArea.getX(), headerArea.getBottom() + 1, 42, 2);
}

void Editor::resized()
{
    staticCaptions.clear();

    // Immer in Basis-Koordinaten layouten; der Zoom transformiert nur den
    // Container. Damit bleibt das Layout bei allen Stufen identisch.
    auto bounds = juce::Rectangle<int> (0, 0, kWindowWidth, kWindowHeight).reduced (kMargin);

    headerArea = bounds.removeFromTop (kHeaderHeight);
    bounds.removeFromTop (kGap);
    globalArea = bounds.removeFromTop (kGlobalHeight);
    bounds.removeFromTop (kGap);
    voicesArea = bounds.removeFromTop (kVoicesHeight);
    bounds.removeFromTop (kGap);
    stepsArea = bounds;

    layoutHeader (headerArea);
    layoutGlobal (globalArea);
    layoutVoices (voicesArea);
    layoutSteps (stepsArea);

    // Export- und Recorder-Knoepfe in der Steps-Titelzeile (M1/M2, ADR 0010).
    // Gruppen (Entscheidung 128): links Zyklus-Export, rechts Live-Aufnahme;
    // die Luecke dazwischen traegt die Trennlinie aus paint().
    if (standalone)
    {
        auto titleRight = stepsArea.reduced (kPanelPadding, 3)
                              .removeFromTop (kZoneTitleHeight)
                              .removeFromRight (940);
        exportButton.setBounds (titleRight.removeFromLeft (72).reduced (0, 1));
        dragButton.setBounds (titleRight.removeFromLeft (70).reduced (0, 1));
        wavButton.setBounds (titleRight.removeFromLeft (60).reduced (0, 1));
        notesButton.setBounds (titleRight.removeFromLeft (60).reduced (0, 1));
        m_groupSeparator = titleRight.removeFromLeft (9);
        recordingStatusLabel.setBounds (titleRight.removeFromLeft (160).reduced (0, 1));
        recButton.setBounds (titleRight.removeFromLeft (52).reduced (0, 0));
        playButton.setBounds (titleRight.removeFromLeft (52).reduced (0, 0));
        stopButton.setBounds (titleRight.removeFromLeft (52).reduced (0, 0));
        clearButton.setBounds (titleRight.removeFromLeft (52).reduced (0, 0));
        saveRecordingButton.setBounds (titleRight.removeFromLeft (80).reduced (0, 1));
        dragRecButton.setBounds (titleRight.removeFromLeft (88).reduced (0, 1));
        recordingTargetBox->setBounds (titleRight.removeFromLeft (130).reduced (0, 0));
    }

    for (const auto& entry : controlCaptions)
    {
        if (entry.anchor == nullptr)
            continue;

        const auto anchor = entry.anchor->getBounds();
        staticCaptions.push_back ({ { anchor.getX(), anchor.getY() - 12, anchor.getWidth(), 11 },
                                    entry.text });
    }

    // Nur der Container skaliert - der Editor bleibt fuer den Host untransformiert.
    m_content.setTransform (m_zoomFactor == 1.0f
                                ? juce::AffineTransform()
                                : juce::AffineTransform::scale (m_zoomFactor));
}

void Editor::layoutHeader (juce::Rectangle<int> area)
{
    auto buttons = area;

    // Von rechts: RESET, START/STOP, ZOOM, Preset (und Bezeichnung, falls
    // sichtbar). Invisible Combo-Buttons bekommen keinen Platz reserviert,
    // damit die Preset-Liste nicht in den Untertitel ("Clock ...") ragt.
    resetButton.setBounds (buttons.removeFromRight (84).reduced (2, 6));

    if (standalone)
        transportButton.setBounds (buttons.removeFromRight (112).reduced (2, 6));

    zoomBox->setBounds (buttons.removeFromRight (110).reduced (2, 6));

    // Bezeichnungsmodus links neben dem Preset-Selektor (Decision 83).
    if (namesBox->isVisible())
        namesBox->setBounds (buttons.removeFromRight (150).reduced (2, 6));

    presetBox->setBounds (buttons.removeFromRight (160).reduced (2, 6));
}

void Editor::layoutGlobal (juce::Rectangle<int> area)
{
    auto inner = area.reduced (kPanelPadding);
    auto titleRow = inner.removeFromTop (kZoneTitleHeight);

    // Metronom-Schalter rechts in der GLOBAL-Titelzeile (nur Standalone,
    // Entscheidung 129); links steht der Zonentitel "GLOBAL".
    if (standalone)
    {
        constexpr int width = 56;
        metronomeHiHatClosedButton.setBounds (titleRow.removeFromRight (width));
        metronomeHiHatButton.setBounds (titleRow.removeFromRight (width));
        metronomeKickButton.setBounds (titleRow.removeFromRight (width));
        metronomeClickButton.setBounds (titleRow.removeFromRight (width));
    }

    constexpr int count = 12;
    const int cellWidth = inner.getWidth() / count;

    const auto cellAt = [&inner, cellWidth] (int index)
    {
        const int x = inner.getX() + index * cellWidth;
        const int width = index == count - 1 ? inner.getRight() - x : cellWidth;
        return juce::Rectangle<int> (x, inner.getY(), width, inner.getHeight()).reduced (3, 0);
    };

    const auto placeKnob = [] (juce::Slider* knob, juce::Rectangle<int> cell)
    {
        knob->setBounds (cell.getX(), cell.getY() + 12, cell.getWidth(), 54);
    };

    const auto placeChoice = [] (juce::ComboBox* box, juce::Rectangle<int> cell)
    {
        box->setBounds (cell.getX(), cell.getY() + 26, cell.getWidth(), 26);
    };

    const auto placeToggle = [] (juce::ToggleButton* button, juce::Rectangle<int> cell)
    {
        button->setBounds (cell.getX(), cell.getCentreY() - 11, cell.getWidth(), 22);
    };

    placeChoice (rootBox, cellAt (0));
    placeChoice (scaleBox, cellAt (1));
    placeChoice (rateBox, cellAt (2));
    placeChoice (directionBox, cellAt (3));
    placeKnob (swingKnob, cellAt (4));
    placeKnob (slackKnob, cellAt (5));
    placeKnob (harmVelocityKnob, cellAt (6));
    placeKnob (harmSpreadKnob, cellAt (7));
    placeToggle (latchButton, cellAt (8));
    placeChoice (outputBox, cellAt (9));
    placeKnob (tempoKnob, cellAt (10));

    // INSTRUMENT-Panel im Global-Bereich (v0.1.6, auf stabile Basis portiert):
    // ComboBox oben, LADEN... und EDITOR nebeneinander darunter.
    if (standalone)
    {
        const auto instCell = cellAt (11);
        instrumentBox->setBounds (instCell.getX(), instCell.getY() + 6,
                                  instCell.getWidth(), 24);

        const int half = instCell.getWidth() / 2;
        loadButton.setBounds (instCell.getX(), instCell.getY() + 34, half - 2, 22);
        editButton.setBounds (instCell.getX() + half + 2, instCell.getY() + 34, half - 4, 22);
    }
}

void Editor::layoutVoices (juce::Rectangle<int> area)
{
    auto inner = area.reduced (kPanelPadding);
    inner.removeFromTop (kZoneTitleHeight);

    constexpr int nameWidth = 56;
    constexpr int columnCount = 7;
    const char* titles[columnCount] = { "AKTIV", "GRAD", "OKTAVE", "VELOCITY",
                                        "FOLGT", "GATE", "KANAL" };

    auto header = inner.removeFromTop (12);
    auto headerCells = header.withTrimmedLeft (nameWidth);
    const int columnWidth = headerCells.getWidth() / columnCount;

    const auto cellAt = [] (juce::Rectangle<int> row, int index, int width)
    {
        return row.withX (row.getX() + index * width).withWidth (width).reduced (3, 0);
    };

    for (int i = 0; i < columnCount; ++i)
        staticCaptions.push_back ({ cellAt (headerCells, i, columnWidth), titles[i] });

    const auto placeKnob = [] (juce::Slider* knob, juce::Rectangle<int> cell, int height)
    {
        knob->setBounds (cell.getX(), cell.getY(), cell.getWidth(), height);
    };

    const auto placeToggle = [] (juce::ToggleButton* button, juce::Rectangle<int> cell)
    {
        button->setBounds (cell.getX(), cell.getCentreY() - 10, cell.getWidth(), 20);
    };

    const char* rowNames[4] = { "THRU", "H1", "H2", "H3" };
    const int rowHeight = inner.getHeight() / 4;
    const int knobHeight = rowHeight;

    // Thru: nur Aktiv, Snap, Velocity und Kanal (Gate ist fix, kein Grad/Oktave/Folgt).
    {
        auto row = inner.removeFromTop (rowHeight);
        staticCaptions.push_back ({ { row.getX(), row.getY(), nameWidth - 6, rowHeight },
                                    rowNames[0] });

        auto cellsArea = row.withTrimmedLeft (nameWidth);

        placeToggle (thruEnableButton, cellAt (cellsArea, 0, columnWidth));
        placeToggle (thruSnapButton, cellAt (cellsArea, 1, columnWidth));
        placeKnob (thruVelocityKnob, cellAt (cellsArea, 2, columnWidth), knobHeight);
        placeKnob (thruChannelKnob, cellAt (cellsArea, 6, columnWidth), knobHeight);
    }

    for (int voice = 0; voice < 3; ++voice)
    {
        auto row = inner.removeFromTop (rowHeight);
        staticCaptions.push_back ({ { row.getX(), row.getY(), nameWidth - 6, rowHeight },
                                    rowNames[voice + 1] });

        auto& controls = voices[static_cast<std::size_t> (voice)];
        auto cellsArea = row.withTrimmedLeft (nameWidth);

        placeToggle (controls.enable, cellAt (cellsArea, 0, columnWidth));
        placeKnob (controls.degree, cellAt (cellsArea, 1, columnWidth), knobHeight);
        placeKnob (controls.octave, cellAt (cellsArea, 2, columnWidth), knobHeight);
        placeKnob (controls.velocity, cellAt (cellsArea, 3, columnWidth), knobHeight);
        placeToggle (controls.follow, cellAt (cellsArea, 4, columnWidth));
        placeKnob (controls.gate, cellAt (cellsArea, 5, columnWidth), knobHeight);
        placeKnob (controls.channel, cellAt (cellsArea, 6, columnWidth), knobHeight);
    }
}

void Editor::layoutSteps (juce::Rectangle<int> area)
{
    auto inner = area.reduced (kPanelPadding);
    inner.removeFromTop (kZoneTitleHeight);

    // Feature 3: Piano-Roll-Zeile quer unter dem Grid reservieren.
    constexpr int rollHeight = 60;
    m_pianoRollArea = inner.removeFromBottom (rollHeight);
    inner.removeFromBottom (6);

    const int columnWidth = inner.getWidth() / 8;

    for (int index = 0; index < 8; ++index)
    {
        auto column = inner.withX (inner.getX() + index * columnWidth).withWidth (columnWidth)
                           .reduced (4, 0);

        m_stepColumnAreas[static_cast<std::size_t> (index)] = column;

        auto& controls = steps[static_cast<std::size_t> (index)];

        auto title = column.removeFromTop (14);
        staticCaptions.push_back ({ title, "S" + juce::String (index + 1) });

        controls.active->setBounds (column.removeFromTop (19));
        column.removeFromTop (4);
        controls.mode->setBounds (column.removeFromTop (22));
        column.removeFromTop (6);

        const auto placePair = [&column] (juce::Slider* left, juce::Slider* right)
        {
            auto row = column.removeFromTop (66);
            const int half = row.getWidth() / 2;

            left->setBounds (row.getX() + 2, row.getY() + 12, half - 4, 54);
            right->setBounds (row.getX() + half + 2, row.getY() + 12, half - 4, 54);
        };

        placePair (controls.offset, controls.velocity);
        column.removeFromTop (5);
        placePair (controls.probability, controls.ratchet);
        column.removeFromTop (6);

        auto maskRow = column.removeFromTop (19);
        const int maskWidth = maskRow.getWidth() / 4;

        for (int voice = 0; voice < 4; ++voice)
            controls.mask[static_cast<std::size_t> (voice)]->setBounds (
                maskRow.getX() + voice * maskWidth + 1, maskRow.getY(), maskWidth - 2, 19);

        // Feature 2: Notenzeile je Step-Spalte (4 Zeilen, Thru/H1/H2/H3).
        column.removeFromTop (4);
        auto& rows = m_noteRowAreas[static_cast<std::size_t> (index)];
        for (int voice = 0; voice < kNumVoices; ++voice)
            rows[static_cast<std::size_t> (voice)] = column.removeFromTop (11);
    }
}

} // namespace heptachord
