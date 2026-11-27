#include "plugin/InstrumentHost.h"

#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <fstream>
#include <algorithm>
#include <map>

namespace heptachord
{

namespace
{
// Vorwaertsdeklaration: wird unten bei den Editor-Fenstern definiert.
void rememberEditorBounds (const juce::String& key, const juce::Rectangle<int>& bounds);

// Debug-Log nur auf Anforderung (Entwicklung/Diagnose ueber
// HEPTACHORD_VST_DEBUG=1). Im normalen Betrieb wird keine Datei geschrieben.
bool vstDebugEnabled()
{
    static const bool enabled =
        juce::SystemStats::getEnvironmentVariable ("HEPTACHORD_VST_DEBUG", {}).isNotEmpty();
    return enabled;
}

void vstLog (const juce::String& line)
{
    if (! vstDebugEnabled())
        return;

    static const double start = juce::Time::getMillisecondCounterHiRes();
    const double ms = juce::Time::getMillisecondCounterHiRes() - start;
    std::ofstream out (debugLogFile().getFullPathName().toStdString(), std::ios::app);
    out << juce::String (ms, 1).toStdString() << "ms " << line.toStdString() << '\n';
}

struct BlockedPluginEntry
{
    const char* fileName;
    const char* reason;
};

// Plugins, die nachweislich im eigenen Code abstuerzen (nicht durch den Host
// verursacht). Reason Rack Plugin 14.0.0 (Build 8573) schreibt wenige
// processBlock-Aufrufe nach dem Start in ungueltige Kanalpuffer (AV bei
// RVA 0x1701850) und korrumpiert beim Entladen den Heap. Siehe ADR 0009.
constexpr BlockedPluginEntry kBlockedPlugins[] =
{
    { "Reason Rack Plugin.vst3",
      "Reason Rack Plugin (Reason Studios) ist in dieser Version nicht mit "
      "Heptachord kompatibel: Das Plugin stuerzt in seinem eigenen Audio-Code "
      "ab. Bitte ein Update des Herstellers installieren." }
};
} // namespace

juce::String blockedPluginReason (const juce::File& file)
{
    const auto name = file.getFileName();

    for (const auto& entry : kBlockedPlugins)
        if (name.equalsIgnoreCase (entry.fileName))
            return entry.reason;

    return {};
}

namespace
{
std::atomic<float> s_allChannelPeak { 0.0f };
}

float vstAllChannelPeak() noexcept
{
    return s_allChannelPeak.load (std::memory_order_relaxed);
}

juce::File debugLogFile()
{
    return juce::File::getSpecialLocation (juce::File::tempDirectory)
             .getChildFile ("opencode")
             .getChildFile ("dbg_audio.txt");
}

// -----------------------------------------------------------------------------
// TestSynthInstrument
// -----------------------------------------------------------------------------

TestSynthInstrument::TestSynthInstrument() = default;

void TestSynthInstrument::prepare (double sampleRate)
{
    m_synth.prepare (sampleRate);
}

void TestSynthInstrument::process (const juce::MidiBuffer& midi, juce::AudioBuffer<float>& buffer)
{
    m_synth.process (midi, buffer);
}

void TestSynthInstrument::reset()
{
    m_synth.reset();
}


// -----------------------------------------------------------------------------
// VstPluginInstrument
// -----------------------------------------------------------------------------

VstPluginInstrument::VstPluginInstrument()
{
    m_formatManager = std::make_unique<juce::AudioPluginFormatManager>();
    juce::addDefaultFormatsToManager (*m_formatManager);
}

VstPluginInstrument::~VstPluginInstrument()
{
    unload();
}

void VstPluginInstrument::prepare (double sampleRate)
{
    vstLog ("PREP begin sr=" + juce::String (sampleRate, 0));
    m_sampleRate = sampleRate;
    if (m_plugin != nullptr)
    {
        // Nicht mehrfach hintereinander mit identischen Werten vorbereiten:
        // manche Plugins (z.B. Reason Rack) initialisieren ihren Audio-Graph
        // bei jedem prepareToPlay neu und geraten dabei in einen defekten
        // Zustand. Nur bei echter Aenderung der Rate neu vorbereiten.
        if (! m_prepared
            || std::abs (m_plugin->getSampleRate() - sampleRate) > 1.0)
        {
            m_plugin->prepareToPlay (sampleRate, 512);
            m_prepared = true;
        }

        // Scratch-Puffer fuer Plugins mit mehr Kanaelen als der Host-Puffer
        // (Multi-Bus-Instrumente wie Osirus/OsTIrus/Reason Rack). Kein
        // Allokieren im Audio-Thread: hier einmal passend vorbereiten.
        const int needed = std::max ({ 2,
                                       m_plugin->getTotalNumInputChannels(),
                                       m_plugin->getTotalNumOutputChannels() });
        m_processBuffer.setSize (needed, 512, false, false, true);
        vstLog ("PREP scratch ch=" + juce::String (m_processBuffer.getNumChannels()));
    }
    vstLog ("PREP end");
}

void VstPluginInstrument::process (const juce::MidiBuffer& midi, juce::AudioBuffer<float>& buffer)
{
    if (m_plugin == nullptr)
        return;

    // VITAL (und andere VST3s) brauchen die MIDI-Eingabe.
    juce::MidiBuffer midiIn (midi);

    // Ein VST3 mit mehreren Ausgangsbussen erwartet fuer JEDEN Bus einen
    // gueltigen Kanalpuffer. Unser Host-Puffer hat nur Stereo; deshalb in
    // einen Scratch-Puffer mit der vollen Kanalzahl prozessieren und danach
    // die ersten beiden Kanaele zurueckkopieren.
    const int neededChannels = std::max ({ buffer.getNumChannels(),
                                           m_plugin->getTotalNumInputChannels(),
                                           m_plugin->getTotalNumOutputChannels() });

    juce::AudioBuffer<float>* processBuffer = &buffer;

    if (neededChannels > buffer.getNumChannels())
    {
        // Sollte durch prepare() bereits passen; nur im Notfall wachsen.
        if (m_processBuffer.getNumChannels() < neededChannels
            || m_processBuffer.getNumSamples() < buffer.getNumSamples())
            m_processBuffer.setSize (neededChannels, buffer.getNumSamples(), false, false, true);

        // Nur die aktuell anliegende Blockgroesse verarbeiten, nicht die
        // Allokationsgroesse: sonst bekommt das Plugin mehr Samples, als der
        // Host tatsaechlich liefert.
        juce::AudioBuffer<float> view (m_processBuffer.getArrayOfWritePointers(),
                                       neededChannels, buffer.getNumSamples());
        view.clear();

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            view.copyFrom (ch, 0, buffer, ch, 0, buffer.getNumSamples());

        processBuffer = &view;
    }

    m_plugin->processBlock (*processBuffer, midiIn);

    // Diagnose: Peak ueber alle Plugin-Kanaele (auch Busse jenseits von 0/1).
    {
        float peak = s_allChannelPeak.load (std::memory_order_relaxed);
        for (int ch = 0; ch < processBuffer->getNumChannels(); ++ch)
            for (int i = 0; i < processBuffer->getNumSamples(); ++i)
                peak = std::max (peak, std::abs (processBuffer->getSample (ch, i)));
        s_allChannelPeak.store (peak, std::memory_order_relaxed);
    }

    if (processBuffer != &buffer)
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.copyFrom (ch, 0, *processBuffer, ch, 0, buffer.getNumSamples());
}

void VstPluginInstrument::reset()
{
    if (m_plugin != nullptr)
        m_plugin->reset();
}

bool VstPluginInstrument::load (const juce::File& file, double sampleRate)
{
    unload();

    if (const auto reason = blockedPluginReason (file); reason.isNotEmpty())
    {
        vstLog ("LOAD blocked " + file.getFileName() + ": " + reason);
        return false;
    }

    if (sampleRate > 0.0)
        m_sampleRate = sampleRate;

    juce::AudioPluginFormat* format = nullptr;
    for (int i = 0; i < m_formatManager->getNumFormats(); ++i)
    {
        auto* f = m_formatManager->getFormat (i);
        if (f != nullptr && f->getName() == "VST3")
        {
            format = f;
            break;
        }
    }
    if (format == nullptr)
        return false;

    // Zuerst scannen, um eine korrekte PluginDescription zu erhalten.
    juce::OwnedArray<juce::PluginDescription> descriptions;
    format->findAllTypesForFile (descriptions, file.getFullPathName());

    if (descriptions.isEmpty())
        return false;

    m_plugin = format->createInstanceFromDescription (*descriptions[0], m_sampleRate, 512);

    if (m_plugin == nullptr)
        return false;

    // Ausgabe-Bus aktivieren: VITAL meldet seinen Main-Out nicht als
    // kDefaultActive, JUCE legt den Bus dadurch deaktiviert an (0 Kanaele)
    // und das Plugin bleibt still. Stereo explizit anfordern. Weitere Busse
    // bleiben in ihrem Default-Zustand; der Prozess-Puffer wird in process()
    // auf die volle Kanalzahl erweitert.
    bool busesLayoutOk = true;
    {
        auto layout = m_plugin->getBusesLayout();

        if (layout.outputBuses.isEmpty())
        {
            busesLayoutOk = false;
        }
        else
        {
            bool layoutChanged = false;

            if (layout.outputBuses[0].isDisabled() || layout.outputBuses[0].size() == 0)
            {
                layout.outputBuses.set (0, juce::AudioChannelSet::stereo());
                layoutChanged = true;
            }

            // Nur bei echter Aenderung anwenden: ein unnoetiges setBusesLayout
            // reinitialisiert den Audio-Graph des Plugins.
            if (layoutChanged)
                busesLayoutOk = m_plugin->setBusesLayout (layout);

            // Zustand der Busse protokollieren (nur im Diagnose-Modus,
            // HEPTACHORD_VST_DEBUG=1 - kein Schreiben im Normalbetrieb).
            if (vstDebugEnabled())
            {
                for (int i = 0; i < layout.outputBuses.size(); ++i)
                    vstLog ("BUSOUT " + juce::String (i)
                            + " ch=" + juce::String (layout.outputBuses[i].size())
                            + " enabled=" + juce::String (! layout.outputBuses[i].isDisabled() ? 1 : 0));
                for (int i = 0; i < layout.inputBuses.size(); ++i)
                    vstLog ("BUSIN " + juce::String (i)
                            + " ch=" + juce::String (layout.inputBuses[i].size())
                            + " enabled=" + juce::String (! layout.inputBuses[i].isDisabled() ? 1 : 0));
            }
        }
    }

    m_plugin->prepareToPlay (m_sampleRate, 512);
    m_prepared = true;
    m_pluginName = m_plugin->getName();

    // Debug: Zustand nach der Aktivierung (ebenfalls nur opt-in).
    vstLog ("LOAD " + m_pluginName
            + " reqRate=" + juce::String (m_sampleRate, 1)
            + " sr=" + juce::String (m_plugin->getSampleRate(), 1)
            + " bs=" + juce::String (m_plugin->getBlockSize())
            + " outCh=" + juce::String (m_plugin->getTotalNumOutputChannels())
            + " inCh=" + juce::String (m_plugin->getTotalNumInputChannels())
            + " outBuses=" + juce::String (m_plugin->getBusCount (false))
            + " inBuses=" + juce::String (m_plugin->getBusCount (true))
            + " layoutOk=" + juce::String (busesLayoutOk ? 1 : 0));
    return true;
}

void VstPluginInstrument::unload()
{
    // Zuerst Fenster und Editor zerstoeren, dann das Plugin — der Editor
    // darf nicht an einem toten AudioProcessor haengen.
    if (m_editorWindow != nullptr)
    {
        rememberEditorBounds (m_pluginName, m_editorWindow->getBounds());
        m_editorWindow->setVisible (false);
        m_editorWindow.reset();  // zerstoert auch den Editor (setContentOwned)
    }
    m_editor.reset();
    m_plugin.reset();
    m_prepared = false;
    m_pluginName.clear();
}

bool VstPluginInstrument::hasEditor() const
{
    return m_plugin != nullptr;
}

// Fenster mit Titelleiste und Schliessen-Button fuer VST-Editor.
namespace
{
// Groesse/Position pro Plugin fuer die laufende Sitzung merken (auch ueber
// einen Instrument-Wechsel hinweg).
std::map<juce::String, juce::Rectangle<int>> s_editorBounds;

// Ein gemerktes Fenster nur dann wiederherstellen, wenn es vollständig im
// nutzbaren Bereich eines Displays liegt. Eine blosse Ueberschneidung
// reicht nicht: Titelzeile und Bedienelemente koennen sonst ausserschirm
// liegen und das Fenster ist nicht mehr bedienbar (Surge-Fall).
bool isUsableEditorBounds (const juce::Rectangle<int>& bounds)
{
    if (bounds.getWidth() < 200 || bounds.getHeight() < 120)
        return false;

    const auto* display = juce::Desktop::getInstance().getDisplays()
                              .getDisplayForRect (bounds);

    return display != nullptr && display->userBounds.contains (bounds.toFloat());
}

void rememberEditorBounds (const juce::String& key, const juce::Rectangle<int>& bounds)
{
    if (! isUsableEditorBounds (bounds))
        return;

    s_editorBounds[key] = bounds;
}

// Ein zu grosses Editor-Fenster (z. B. Surge XT) wird von centreWithSize mit
// negativer Position platziert - Titelzeile und Bedienelemente sind dann
// nicht mehr erreichbar. Mindestens eine bedienbare Ecke muss im sichtbaren
// Bereich liegen; die Groesse bleibt erhalten, damit der Editor nicht
// abgeschnitten wird.
void placeEditorWindow (juce::Component& window, const juce::Rectangle<int>& preferred)
{
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();

    if (display == nullptr)
    {
        window.setBounds (preferred);
        return;
    }

    const auto area = display->userBounds.toFloat().getSmallestIntegerContainer().reduced (4);
    auto bounds = preferred;

    const int minVisibleWidth = juce::jmin (200, area.getWidth());
    const int minVisibleHeight = juce::jmin (60, area.getHeight());

    const int x = juce::jlimit (area.getX(),
                                juce::jmax (area.getX(), area.getRight() - minVisibleWidth),
                                bounds.getX());
    const int y = juce::jlimit (area.getY(),
                                juce::jmax (area.getY(), area.getBottom() - minVisibleHeight),
                                bounds.getY());

    bounds.setPosition (x, y);
    window.setBounds (bounds);
}

juce::Rectangle<int> rememberedEditorBounds (const juce::String& key)
{
    const auto it = s_editorBounds.find (key);
    return it != s_editorBounds.end() ? it->second : juce::Rectangle<int> {};
}

class VstEditorWindow : public juce::DocumentWindow
{
public:
    VstEditorWindow (const juce::String& name, VstPluginInstrument* ownerIn)
        : juce::DocumentWindow (name, juce::Colours::darkgrey,
                                juce::DocumentWindow::allButtons),
          owner (ownerIn)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, true);
    }

    void closeButtonPressed() override
    {
        if (owner != nullptr)
        {
            rememberEditorBounds (owner->getName(), getBounds());
            owner->hideEditor();
        }
    }

    VstPluginInstrument* owner = nullptr;
};
} // namespace

void VstPluginInstrument::showEditor (juce::Component* /*parent*/)
{
    if (m_plugin == nullptr)
        return;

    // Fenster schon vorhanden (z.B. nach dem Schliessen mit X): nur wieder
    // anzeigen — der Editor bleibt erhalten, damit ein zweites Oeffnen
    // jederzeit funktioniert.
    if (m_editorWindow != nullptr)
    {
        const auto saved = rememberedEditorBounds (m_pluginName);
        if (! saved.isEmpty() && isUsableEditorBounds (saved))
            placeEditorWindow (*m_editorWindow, saved);
        else
        {
            m_editorWindow->centreWithSize (m_editorWindow->getWidth(),
                                            m_editorWindow->getHeight());
            placeEditorWindow (*m_editorWindow, m_editorWindow->getBounds());
        }

        m_editorWindow->setVisible (true);
        m_editorWindow->toFront (true);
        return;
    }

    if (m_editor == nullptr)
        m_editor.reset (m_plugin->createEditorIfNeeded());

    if (m_editor == nullptr)
        return;

    auto* window = new VstEditorWindow (m_plugin->getName(), this);
    m_editorWindow.reset (window);
    window->setContentOwned (m_editor.release(), true);

    const auto saved = rememberedEditorBounds (m_pluginName);
    if (! saved.isEmpty() && isUsableEditorBounds (saved))
        placeEditorWindow (*window, saved);
    else
    {
        window->centreWithSize (window->getContentComponent()->getWidth(),
                                window->getContentComponent()->getHeight());
        placeEditorWindow (*window, window->getBounds());
    }

    m_editorWindow->setVisible (true);
    m_editorWindow->toFront (true);
}

void VstPluginInstrument::hideEditor()
{
    // Nur verstecken — Fenster und Editor bleiben erhalten, damit der
    // EDITOR-Knopf den Editor jederzeit wieder oeffnen kann. Position und
    // Groesse werden gemerkt und beim naechsten Oeffnen wiederhergestellt.
    if (m_editorWindow != nullptr)
    {
        rememberEditorBounds (m_pluginName, m_editorWindow->getBounds());
        m_editorWindow->setVisible (false);
    }
}

bool VstPluginInstrument::isEditorOpen() const
{
    return m_editorWindow != nullptr && m_editorWindow->isVisible();
}

juce::String VstPluginInstrument::getName() const
{
    return m_pluginName.isNotEmpty() ? m_pluginName : "VST-Plugin";
}

// Generische Programmnamen vieler VSTs sind als Dateiname wertlos.
bool isGenericPatchName (const juce::String& name)
{
    const auto lower = name.trim().toLowerCase();

    if (lower.isEmpty())
        return true;

    static const char* prefixes[] = {
        "init", "initial", "default", "program", "preset",
        "factory", "untitled", "basic", "patch"
    };

    for (auto* prefix : prefixes)
    {
        const juce::String p (prefix);

        if (lower == p)
            return true;

        if (lower.startsWith (p))
        {
            const auto rest = lower.substring (p.length()).trim();

            if (rest.isEmpty() || rest.containsOnly ("0123456789 -_#."))
                return true;
        }
    }

    return false;
}

int VstPluginInstrument::numPrograms() const noexcept
{
    return m_plugin != nullptr ? m_plugin->getNumPrograms() : 0;
}

int VstPluginInstrument::currentProgram() const noexcept
{
    return m_plugin != nullptr ? m_plugin->getCurrentProgram() : -1;
}

juce::String VstPluginInstrument::patchName() const
{
    if (m_plugin == nullptr)
        return {};

    const int program = m_plugin->getCurrentProgram();

    if (program < 0)
        return {};

    const auto name = m_plugin->getProgramName (program);
    return isGenericPatchName (name) ? juce::String {} : name;
}

// -----------------------------------------------------------------------------
// Factory
// -----------------------------------------------------------------------------

std::unique_ptr<Instrument> createTestSynthInstrument()
{
    return std::make_unique<TestSynthInstrument>();
}

std::unique_ptr<Instrument> createVstPluginInstrument()
{
    return std::make_unique<VstPluginInstrument>();
}

} // namespace heptachord
