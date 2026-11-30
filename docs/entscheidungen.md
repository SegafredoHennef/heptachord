# Entscheidungs-Log

Kurzprotokoll der Grill-Runden. ADRs nur für harte, schwer umkehrbare
Entscheidungen; alles andere steht hier.

## Runde 1

1. **Produktform** — ein Build, kein Audio im Plugin; Standalone mit Test-Synth.
   Siehe ADR 0001 (in Runde 2 auf Instrument mit stillem Bus korrigiert).
2. **Lizenz** — AGPLv3, öffentliches Repo. Siehe ADR 0002.
3. **Plattform/Hosts v1** — Windows 10/11, VST3; Live, Reaper, Bitwig, Cubase.
   macOS/CLAP nach v1.
4. **Projektstart** — neues Repo `Heptachord`, `astropath` bleibt Analyse-Archiv;
   JUCE als Submodule, Catch2 per FetchContent.
5. **Eingangsnote** — monophon, Last-Note-Priority; Basisgrad gerastet; Thru
   gibt die Rohnote aus.
6. **Step-Modi** — Play, Hold, Rest, Ratchet; `sN.offset` transponiert nur
   H1–H3.
7. **v1-Schnitt** — ohne Mod-Matrix, Free-Rate, MPE, MIDI-Learn; die sechs
   CV-Funktionen werden host-automatisierbare Parameter.
8. **Parameter/Preset** — deklarative Tabelle als SoT, JSON-Presets mit
   `schemaVersion`. Siehe ADR 0003.
9. **Velocity/Gate** — multiplikativ, `hN.velocity = 0` folgt der Eingabe.

## Runde 2

10. **Thru-Gate** — alle vier Stimmen sind gestept. Siehe ADR 0004.
11. **Deklaration** — VST3-Instrument mit stillem Stereo-Bus, Kategorie
    `Instrument|Synth`. Siehe ADR 0001.
12. **Kanäle** — `output.mode` `Multi` (1–4) / `Single`. Siehe ADR 0005.
13. **Clock** — läuft ab Transport-Start kontinuierlich; Gates nur bei
    gehaltener Note; `reset` setzt am nächsten Step-Rand auf Step 1.
14. **Swing/Slack** — Swing verzögert ungerade Steps bis 75 % der Step-Länge;
    Slack global −100…+100 ms, additiv, auf < 1 Step geklemmt; kein
    Per-Step-Slack in v1.
15. **Latch** — hält die zuletzt gespielte Note, hält nur die Eingangsnote,
    nicht die Gates; Aus/`reset`/Preset-Wechsel löscht sie.
16. **Split** — `keyboardSplit` gestrichen; `thru.snap` = „Thru mitrasten",
    Default aus.
17. **Retune** — Skalen-/Grundton-/Preset-Wechsel wirken am nächsten Step-Rand.
18. **Notenhaushalt** — Kanäle paarweise verschieden; Pitchwechsel per
    Note-Off/Note-On am Step-Rand, kein Pitchbend; All-Notes-Off bei Stop und
    Preset-Load.
19. **Undo/Presets** — nur Host-Undo; 8 Factory-Presets (eine Referenz je
    Skala), 4 Kombinationen in M5.
20. **Test-Referenz** — unabhängige Python-Implementierung erzeugt die
    12×8×4-CSV; C++-Tests lesen sie; dazu Property-Tests.

## Runde 3

21. **Rate-Basis** — 1.0 = ein Takt (4/4), also
    `stepSeconds = rate × 4 × 60/BPM`; unsere Definition, im Binary nicht
    beweisbar.
22. **Name** — *Heptachord*, Hersteller „Blakkmoon Audio", Bundle-ID
    `com.blakkmoon.heptachord`. Siehe ADR 0006.
23. **Stimmenmaske** — pro Step und Stimme, vier Bools (`sN.v1…v4`).
24. **Step-Modus** — pro Step global; `sN.ratchet` 2…8 nur bei Modus Ratchet.
25. **Probability** — in v1, Default 100 %, wirkt nur bei Play/Ratchet.
26. **degree/octave** — `degree` diatonisch, `octave` chromatisch danach.
27. **GUI** — zwei Ebenen; Step-Detail als ausklappbares Panel unter dem Grid.
28. **Default-Preset** — C Dur, 1/8, H1 +2 / H2 +4 / H3 +6 (Cmaj7), Gate 50 %.
29. **Standalone** — eigener Transport (120 BPM, Leertaste), MIDI-Clock erst
    M6; Test-Synth 4-stimmig (Sägezahn, Tiefpass, ADSR).

## Runde 4

30. **Name/Identität** — Heptachord, `com.blakkmoon.heptachord`, „Blakkmoon
    Audio", Preset-Endung `.heptachord`. Siehe ADR 0006.
31. **Parameter-Quelle** — `parameters.toml` ist die SoT; `docs/02-parameter.md`
    wird daraus generiert. Siehe ADR 0003.
32. **Velocity-Einheiten** — überall Prozent, 0…200 %, Default 100 %; intern
    multiplikativ, geklemmt auf 1…127.
33. **Gate** — 5…100 %, hart an der Step-Kante geklemmt; kein Überlappen in v1.
34. **`sN.offset`** — diatonisch, ±7 Skalenschritte; einzige Chromatizität
    bleibt `hN.octave`.
35. **`harm.spread`** — `spread_i = 1 − spread × (i−1)/2`, i = H1…H3
    (Default 0.3 → 100/85/70 %).
36. **`sN.active` vs. Rest** — beides bleibt: inaktiv nimmt den Slot aus dem
    Zyklus (PingPong/Random laufen nur über aktive Steps), Rest lässt das Raster
    stehen.
37. **Stimmenmaske** — 32 Einzel-Bools im Parameterraum, intern Bitmaske; kein
    Bitmasken-Parameter nach außen.
38. **Single-Modus** — `thru.channel` ist der Master-Kanal, `hN.channel` wird
    ignoriert, Werte bleiben gespeichert.
39. **`reset`** — bleibt als Trigger; `stepTrig` entfällt.
40. **ID-Freeze** — Golden File `tests/parameter_ids.txt`, CI bricht bei
    ID-Änderung; Änderung nur mit `schemaVersion`-Erhöhung und Migration.

## Runde 5

41. **JUCE** — 9.0.5 als Submodule auf den Tag-Commit gepinnt; Fallback bei
    Build-Blockern: 8.0.15.
42. **Toolchain** — MSVC 2022 (v143), C++20, CMake ≥ 3.28; Presets `vs2022`
    (MSBuild) und `ninja-ci` (Ninja).
43. **Targets** — `heptachord_core` (ohne JUCE), `heptachord_tests` (Catch2,
    nur Core), `heptachord_plugin`, `heptachord_standalone`. Siehe ADR 0007.
44. **Catch2** — v3 per FetchContent, exakter Tag, `GIT_SHALLOW`.
45. **CI** — GitHub Actions, `windows-latest`, Debug/Release; pluginval mit
    `--strictness-level 5` nur auf Release, blockiert den Merge.
46. **JSON** — nur in der Plugin-Schicht (`juce::var`); Core arbeitet mit einem
    flachen Struct. `schemaVersion` ganzzahlig ab 1, höhere Version = Fehler.
47. **Python-Referenz** — 3.12, nur Standardbibliothek; CSV eingecheckt, CI
    regeneriert und schlägt bei Abweichung fehl.
48. **Release v1** — ZIP mit VST3/Standalone/Presets, keine Signierung,
    SmartScreen-Hinweis in der README.
49. **Versionierung** — SemVer ab `0.1.0` (nach M1), Tags `v0.1.0`; `1.0.0` bei
    v1; `schemaVersion` davon unabhängig.
50. **Doku** — `docs/03-spezifikation.md` als einzige Verhaltensspezifikation;
    der alte Clone-Plan bleibt im Archiv.
51. **M0 Definition of Done** — Repo + LICENSE + README, JUCE gepinnt,
    `parameters.*` vollständig, Generator + Golden File, VST3/Standalone bauen,
    Pluginval Stufe 5 in Reaper, CI grün, ein Commit.
52. **Korrektur zu 31** — Die Parameter-Quelle ist **`parameters.toml`**, nicht
    YAML: `tomllib` ist in der Python-Standardbibliothek, PyYAML wäre eine
    zusätzliche Build-Abhängigkeit. Inhalt und Bedeutung bleiben wie in ADR
    0003 beschrieben.

## Runde 6 (Präzisierung der Spezifikation)

Aus dem Schreiben von `docs/03-spezifikation.md` (Entscheidung 50) ergaben sich
Lücken, die die bisherigen Entscheidungen nicht abdeckten. Sie sind hier
festgehalten; die vollständige Begründung steht in der Spezifikation.

53. **Velocity-Folge** — `hN.follow = true` (Default) heißt: `hN.velocity` wird
    ignoriert, die Stimme spielt die Eingangs-Velocity (mal Spread, mal
    Step-Akzent). `follow = false` heißt: `hN.velocity` wirkt als Faktor auf die
    Eingangs-Velocity. Damit ersetzt `follow` die frühere Konvention
    „`hN.velocity = 0` folgt der Eingabe" (Nr. 9) — 0 % ist jetzt ein
    Sonderfall, der auf 1 geklemmt wird.
54. **Rastung** — `snapToScale` rastet **root-relativ**: die Kandidaten sind
    `root + 12·k + skala[i]`, nicht absolute C-Dur-Töne. Die bisherige
    Implementierung nimmt implizit Root C an und wird in M1 umgestellt.
55. **Thru-Gate** — in v1 gibt es keinen Gate-Parameter für die Thru-Stimme;
    ihr Gate ist fest 100 % der Schrittlänge. Ein `thru.gate` ist Kandidat für
    v1.1 und würde eine `schemaVersion`-Erhöhung brauchen (Nr. 40).
56. **Step-Akzent** — `sN.velocity` wirkt auf **alle** Stimmen des Steps,
    auch auf Thru. `harm.spread` wirkt dagegen nur auf H1–H3.
57. **Ratchet-Verteilung** — Treffer `k` (0-basiert) bei
    `Step-Grenze + k · stepSeconds / ratchet`; die Gate-Länge wird zusätzlich
    auf `stepSeconds / ratchet` geklemmt. Die Wahrscheinlichkeit wird **pro
    Treffer** gewürfelt, nicht pro Step.
58. **Traversal** — Die Richtung läuft über die *aktiven* Steps. PingPong
    wiederholt die Endpunkte nicht (`0 … k−1, k−2 … 1, 0, 1 …`), Zufall darf
    denselben Step zweimal hintereinander wählen. Swing wirkt auf die geraden
    Traversal-Slots (2., 4. …), Slack global auf alle.
59. **Hold** — Der Trigger wird einmal gesetzt; die Note wird über Step-Grenzen
    hinweg gehalten und erst beendet, wenn ein Step kommt, in dem die Stimme
    nicht maskiert ist oder der Modus Play/Ratchet gilt.
60. **Präzisierungen** — Die in der Spezifikation mit `[Präzisierung]`
    markierten Festlegungen gelten als verbindlich, bis sie hier bestätigt oder
    geändert werden.

## Runde 7 (M1 — Step-Engine)

61. **Velocity-Gruppenfaktoren** — `thru.velocity` wirkt auf die Thru-Stimme,
    `harm.velocity` auf H1–H3. Beide bilden die Velocity-CV-Eingänge des
    Originals ab (`CV_In_ThruVel`, `CV_In_HarmVel`). `hN.velocity` ist der
    zusätzliche Stimmentrim und wirkt nur bei `follow = false`. Die Formel in
    `docs/03-spezifikation.md` 6.2 war zuvor unvollständig.
62. **Basisgrad-Nullpunkt** — Der diatonische Grad zählt vom **tiefsten
    Vorkommen des Grundtons** (MIDI `root … root+11`). Der absolute Wert ist
    beliebig, solange die Rechnung konsistent bleibt; festgelegt wurde er
    deshalb, damit die Python-Referenz (Nr. 47) denselben Nullpunkt benutzt.
63. **PingPong** — Die Folge startet beim ersten aktiven Step und wiederholt
    die Endpunkte nicht: `0 … k−1, k−2 … 1, 0, 1 …`. Bei zwei aktiven Steps
    wechselt die Richtung, bei einem bleibt der Cursor stehen.

## Runde 8 (M2a — Ereignisschicht)

64. **Zeitmodell** — Die Slot-Position kommt aus der **Host-ppq**
    (`n = floor(ppq / Slotlänge)`); innerhalb des Blocks wird sie sample-genau
    fortgeschrieben und gegen die Host-ppq geprüft. Weicht der Host um mehr als
    eine Viertel-Slotlänge ab (Locate, Loop-Sprung, Tempoänderung), gilt der
    Host: All-Notes-Off, Traversal beginnt neu beim ersten aktiven Step. Ohne
    Host-Position läuft die Uhr intern weiter. Ein reiner Sample-Zähler oder
    eine blockweise Quantisierung wäre einfacher, würde aber nach einem Locate
    versetzt weiterlaufen bzw. bis zu einer Blocklänge jittern.
65. **Wahrscheinlichkeit pro Stimme und Treffer** — Der Wurf für
    `sN.probability` fällt **pro Stimme und pro Treffer**, nicht einmal pro
    Step. Bei gleicher Wahrscheinlichkeit dürfen also Thru und H1 anschlagen,
    während H2 und H3 ausfallen. Bei 0 % schlägt keine Stimme an, bei 100 %
    jede. Die Gate-Länge ist davon unabhängig.
66. **Ereignisreihenfolge im Block** — Bei gleichem Sample-Offset gilt:
    Gate-Ende (Note-Off), Host-Eingabe, Ratchet-Treffer, Slot-Beginn. Damit
    steht an jeder Step-Grenze das Note-Off vor dem Note-On, und ein
    eintreffendes Note-Off wirkt noch vor dem Trigger dieser Grenze. Gate-Enden
    und laufende Slots werden über die Blockgrenze hinaus weitergereicht, nicht
    abgeschnitten.

## Runde 9 (M2b — Anbindung und Standalone)

67. **`reset` ist flankengetriggert** — Das Plugin löst nur beim Übergang
    0 → 1 aus und schreibt den Parameter nicht zurück. Ein dauerhaft auf 1
    gehaltener Wert (hängender Taster, gehaltene Automation) setzt das Raster
    damit nicht in jedem Block neu. Vorteil gegenüber dem Rückschreiben: die
    Host-Automation bleibt unangetastet.
68. **Kanalwechsel beendet Noten** — Ändert sich die Kanalbelegung
    (`output.mode`, `thru.channel`, `hN.channel`), bekommen die **verlassenen**
    Kanäle sofort ein All-Notes-Off; die Engine setzt zusätzlich ihren
    Stimmenzustand zurück. Ohne das bliebe eine klingende Note auf dem alten
    Kanal hängen, weil das nächste Gate-Ende auf dem neuen Kanal läge.
69. **Test-Synth nur im Standalone** — Der Standalone bekommt einen
    4-stimmigen Sägezahn-Synth (Tiefpass, ADSR) und einen eigenen Transport
    (120 BPM, Leertaste oder Knopf). Der VST3-Ausgang bleibt still, damit die
    Kategorie „Instrument" erhalten bleibt und der Host keine Fremd-Audioquelle
    bekommt. Beide nutzen denselben Core.

## Runde 10 (M3 — Editor)

70. **Einseitiges Layout mit drei Zonen** — Der Editor zeigt alles auf einer
    fixen Seite von 1000×664 logischen Pixeln: oben die globale Leiste, in der
    Mitte die Stimmen (Thru + H1–H3 als Zeilen), unten die acht Step-Spalten.
    Alle 115 Parameter sind gleichzeitig bedienbar, ohne Reiter oder
    ausklappbare Panels aus Nr. 27. Die feste Größe hält das Raster der
    Step-Spalten stabil und macht die Erweiterung nach unten (Nr. 27) für v1
    überflüssig.
71. **Anbindung über `AudioProcessorValueTreeState`** — Jedes Control hängt mit
    einer `SliderAttachment`/`ComboBoxAttachment`/`ButtonAttachment` direkt am
    APVTS; es gibt keinen doppelten Zustand im Editor. Der Reset-Knopf ruft
    `Processor::triggerReset()` auf und setzt keinen Parameter (Nr. 67). Die
    Beschriftungen (Regler-Captions, Zonentitel, Step-Nummern) werden in
    `paint()` aus Anker-Rechtecken gezeichnet, nicht als eigene `Label`-Kinder;
    so bleibt die Kinderzahl bei genau einem Control je Parameter.
72. **Eigenes dunkles Look-and-Feel, eine Akzentfarbe** — Ein eigener
    `LookAndFeel_V4`-Ableger zeichnet Regler, Combos, Toggles und Knöpfe; Farbe
    `#FF8A3D` ist der einzige Akzent (Wert, aktiv, Fokus), dazu drei
    Flächentöne (Hintergrund `#13161A`, Panel `#1B1F25`, erhöht `#232830`) und
    Text `#E8E6E1`. Der echte Lauf zeigte zu kleine Regler: Einzug 7 → 3.5 px,
    Ringbreite 0.16 → 0.15 des Radius, Reglerhöhe 54 px; die Tooltips kommen
    direkt aus `parameters.toml` (`note`-Feld), damit die Doku nicht doppelt
    gepflegt wird.

## Runde 11 (M5 - Presets + QWERTZ-Keyboard)

73. **QWERTZ-Mini-Klaviatur im Standalone** - A-K spielen C bis C einer Oktave
    (weisse Tasten, C-Dur), Y oder Z senkt die Oktave, X hebt sie (klemmt auf
    -2..+2), Leertaste ist der Transport. JUCE liefert auf Windows den
    Zeichencode der Beschriftung, daher funktioniert das Mapping layout-
    unabhaengig: QWERTY und QWERTZ brauchen keine Erkennung. Nur die
    Plugin-Schicht; der Core kennt keinen Unterschied (ADR 0007).
74. **Tastatur-Noten laufen als MIDI in den Eingangspuffer** - Der Editor
    injiziert Note-On/Off in einen mutex-geschuetzten MidiBuffer im Processor;
    processBlock mischt ihn vor der Bridge in midiMessages. Der Guard
    isStandalone() stellt sicher, dass im VST3 nichts ankommt. Note-Off wird
    ueber keyStateChanged + isKeyCurrentlyDown geliefert, Fokusverlust und
    Destruktor schicken alle Noten aus.
75. **Preset-Selektor in der Kopfzeile** - Eine Combo mit den 8 Factory-
    Presets; die Auswahl laedt per setValueNotifyingHost in das APVTS
    (Trigger reset ausgenommen, Nr. 67) und schickt danach All-Notes-Off
    (Spezifikation 8.2/8.3). Kein doppelter State: Quelle bleibt das APVTS.
76. **Weg ueber Normalisierung** - Presets speichern reale Parameterwerte
    (Choice = Index, Bool = 0/1); beim Laden rechnet
    Preset::normalizedValues() in die APVTS-Form 0..1 um. Ein Roundtrip-Test
    sichert Wert -> normalisiert -> Wert ab.
77. **Factory-Preset-Suchpfade** - HEPTACHORD_PRESETS_DIR (Tests), sonst
    Arbeitsverzeichnis/presets, Binary-Verzeichnis/presets und dessen
    Elternverzeichnis/presets (der Standalone liegt in Release/Standalone,
    die Dateien in Release/presets). Schlecht geladene Factory-Presets werden
    still uebersprungen; der Editor zeigt die gefundenen Namen.

## Runde 12 (M6 - MIDI-Clock)

78. **Automatischer erster MIDI-Eingang** - Der Standalone oeffnet beim
    Prepare den ersten verfuegbaren MIDI-Eingang (MidiInput::openDevice) und
    zeigt seinen Status im Editor-Header. Keine Auswahl-Combo (Scope). Kein
    Geraet oder Oeffnen fehlgeschlagen = stiller Fallback auf 120 BPM plus
    manuellem Transport; das Verhalten ohne Clock bleibt identisch zu M5.
    Das VST3 oeffnet keinen Eingang; dort ist der Host-PlayHead die Quelle.
79. **BPM aus 24 Clock-Intervallen** - Ein Viertel = 24 F8; der Tracker
    fuehrt einen Ring der letzten 25 Zeitstempel und rechnet
    bpm = 60 / (t[24] - t[0]), geklemmt auf 30..300 BPM. Die Mittelung
    dampaeft Jitter des Masters; ohne volle 24 Intervalle gilt der Default
    120 BPM. ppq = Clocks/24 seit FA.
80. **Transport und Timeout** - FA startet (ppq = 0), FC stoppt, FB setzt
    ohne Positionsverlust fort; Leertaste/Knopf bleiben zusaetzlich manuell,
    die Clock hat Vorrang, solange sie aktiv ist. 2 s ohne F8 beenden die
    Clock-Quelle: die Position wird einmal uebernommen, danach laeuft der
    Fallback (120 BPM, manueller Transport). Der Timeout verhindert, dass ein
    ausgeschalteter Master das Plugin einfriert.

## Runde 13 (Bugfix Standalone-Klaviatur)

81. **VK-Codes normalisieren** - juce::KeyPress liefert auf Windows bei
    echter Tastatureingabe WM_KEYDOWN-Werte (VK-Codes, 'A'..'Z' = 65..90);
    Zeichencodes ('a'..'z') erreichen keyPressed nur ueber Texteingabe-Pfade,
    da JUCE TranslateMessage nur mit fokussiertem Text-Input-Target aufruft.
    mapKey normalisiert daher VK-Codes auf die Zeichencodes der Tabelle.
    Regressionstest in tests/test_computerkeyboard.cpp. Betroffen war nur
    die Standalone-Mini-Klaviatur (v0.1.0: tot, nur Leertaste wirkte);
    MIDI-Eingang, Presets, Skala und Engine waren korrekt (Ende-zu-Ende
    mit keybd_event-Probe verifiziert).

## Runde 14 (96er-Matrix + Bezeichnungsmodus)

82. **96 Factory-Presets als Grundton-x-Skala-Matrix** - 12 Grundtoene x 8
    Skalen, Slot i = Grundton*8 + Skala; Dateinamen sind nummerierte stabile
    chromatische IDs mit deutschen Buchstaben-Slugs
    (heptachord_89_h_dur.heptachord). Je Skala bleibt das Charakter-Muster
    der bisherigen Presets p1..p8 erhalten, nur der Grundton transponiert.
    Preset::factoryPresets() sortiert Dateien nach Dateinamen
    (findChildFiles garantiert keine Ordnung); der JSON-`name` bleibt die
    deutsche Kanon-Form (Grundton zuerst, z. B. "H Moll"), Anzeigenamen
    leitet der Editor aus root + Skala + names.mode ab. Erzeugung nur ueber
    tools/gen_presets.py. Bugfix dabei entdeckt und gefixt (User-Freigabe
    Runde 87): die Overrides standen als tote Unterstrich-Schluessel
    ("s3_mode") in den Dateien und wurden beim Laden still ignoriert - die
    Charakter-Pattern der 8 Factory-Presets waren nie hoerbar. Der Generator
    schreibt jetzt die echten IDs ("s3.mode"); heptachord_01_c_dur bleibt
    byte-identisch (leeres Muster), 7 C-Dateien aendern Inhalt auf das
    dokumentierte Muster. Tests: Matrix-Struktur, C-gegen-F-Pattern,
    deutsche Kanon-Namen (test_preset.cpp).
83. **names.mode - Bezeichnungsmodus als Anzeige-Option** - Ein Choice-
    Parameter (Index 9, nach `reset` in der Global-Sektion) mit 3 Eintraegen:
    Deutsch (C, Cis, ..., Ais, H; Dur, Dorisch, ...), International (b)
    (C, Db, ..., Bb, B) und International (#) (C, C#, ..., A#, B). Default
    Deutsch. Betrifft nur die Anzeige: root-/scale-Combo-Labels und
    Preset-Anzeigenamen leiten sich ab (src/core/NoteNames.h); die Skalen
    heißen international Major/Minor/Harmonic Minor/Melodic
    Minor/Dorian/Phrygian/Lydian/Mixolydian. Preset-Wechsel setzt den Modus
    nicht zurueck (applyPreset ueberspringt id_names_mode); keine eigene
    Persistenz (Standalone: pro Sitzung, Host-Zustand im VST3 wie ueblich).
    Platzierungs-Hinweis: ein `[[param]]` am toml-Dateiende haette Index 15
    ergeben (Familien expandieren nach den [[param]]-Bloecken); die
    Global-Sektion nach `reset` ist die saubere Stelle - IDs sind
    eingefroren, nur der Index ist neu. Der bisherige 11. Ton "B" wurde zu
    "H" repariert (Mischzustand). Kopfzeilen-Combo "Bezeichnungen" ohne
    Beschriftung (ASCII-Schreibweise b/# in den Eintraegen), Untertitel
    ohne "Stepwise Harmonizer" (Platz), Preset-Combo 200 -> 160 px,
    namesBox 150 px. root/scale-Combos werden bei Moduswechsel per
    ParameterListener + callAsync neu beschriftet; Items-Indices bleiben
    stabil, damit die Attachments weiterbinden.

## Runde 15 (MIDI-Export v0.1.3)

84. **M1 - deterministischer MIDI-Export eines Zyklus** - Der Standalone
    rendert genau einen Zyklus (alle aktiven Steps einmal in
    Traversal-Reihenfolge) ueber dieselbe Planung wie die Live-Engine
    (src/core/MidiRender.cpp nutzt StepPlanner, StepSequencer, applyStep).
    Feste Zufallsquelle (Seed 1) fuer Wahrscheinlichkeit und Richtung
    "Zufall" -> bitgleicher Export bei identischen Parametern (Tests
    test_midirender.cpp/test_midiexport.cpp). Letzte Eingangsnote, sonst
    C4 (MIDI 60) als Fallback. Kein Eingriff in den Audio-Thread, kein
    Host-Transport, kein Wiederholungszaehler (Loopen macht die DAW).
    Core-Render JUCE-frei (ADR 0007); juce::MidiFile nur in der
    Plugin-Schicht (src/plugin/MidiExport.cpp).
85. **M2 - Drag & Drop MIDI** - Der Standalone schreibt eine temporaere
    .mid-Datei (System-Temp/Heptachord/) und startet einen nativen
    External-Drag aus der Steps-Titelzeile ("DRAG"-Knopf). Der Editor ist
    selbst der DragAndDropContainer; der Drag beginnt in mouseDrag nach
    5 px (JUCE 9: startDragging mit Array<var> von Dateipfaden). M3
    (WAV durch den Test-Synth) bleibt spaeterer Bedarf.
86. **Export-Format und Bedienung** - Standard-MIDI Format 1, PPQ 480,
    vier Spuren (0 Thru, 1..3 H1..H3), Tempo-Meta aus der aktuellen
    Standalone-BPM (clockBpm() oder 120 Fallback) plus 4/4-Takt in
    Spur 0. Gate-Enden und Hold-Ketten werden als Note-Offs
    mitgeschrieben; eine ueber das Zyklusende hinaus klingende Note
    endet im File danach. Negativer Slack wird auf Tick 0
    normalisiert. EXPORT- und DRAG-Knopf rechts in der Steps-
    Titelzeile (dort ist Platz; die Kopfzeile ist knapp), nur im
    Standalone - im VST3 zeichnet die DAW auf. Dateiname:
    Heptachord_<Grundton>_<Skala>_<Rate>.mid in ASCII
    (z. B. Heptachord_C_Dur_1-8.mid). JUCE 9: kein modales
    FileChooser/MessageBox (launchAsync/showMessageBoxAsync).

## Runde 16 (WAV-Export M3)

87. **M3 - WAV-Export des Test-Synths** - Der Standalone rendert einen
    Zyklus durch den Test-Synth (Saegezahn + Tiefpass + ADSR) und schreibt
    ein 16-Bit-WAV (src/plugin/AudioExport.cpp). JUCE 9: Stream-Ownership
    durch den AudioFormatWriter (createWriterFor mit unique_ptr<OutputStream>),
    da der deprecated Raw-Pointer-Overload den Stream loescht und einen
    Stack-FileOutputStream doppelt freigeben wuerde. Render ueber einen
    einzigen Block (alle Events mit absoluten Sample-Positionen), 2 Sekunden
    Tail fuer ausklingende Noten. "WAV"-Knopf rechts in der Steps-
    Titelzeile, standalone-only, analog zu EXPORT/DRAG. Dateiname
    Heptachord_<Grundton>_<Skala>_<Rate>.wav (ASCII). Tests in
    tests/test_audioexport.cpp (gueltiges WAV, Peak > 0, leerer Zyklus,
    Dateiname).

## Runde 17 (NOTEN-Export)

88. **NOTEN-Export: MIDI + Text mit Step-Spalte** - Der NOTEN-Knopf
    schreibt ueber einen einzigen Speichern-Dialog zwei Dateien mit gemeinsamer
    Basis (<basis>.mid, <basis>.txt); der Vorschlag come aus
    MidiExport::suggestedFileName. Der Text bleibt kommasepariert mit
    Metadaten-Kommentaren, hat aber jetzt eine konsistente
    `Step,Tick,Channel,Pitch,Velocity,Event`-Spaltenzeile: `step` ist die
    1-basierte Step-Nummer (1..8) aus dem Core-Render (RenderedNote.step);
    Note-Offs tragen den Step des zugehoerigen Note-Ons - auch Gate-Enden
    und Hold-Offs am Zyklusende. Damit hat jede Datenzeile genau so viele
    Felder wie der Header (vorher fehlte Step). Die MIDI-Datei nutzt den
    bewaehrten MidiExport-Pfad; Tests in tests/test_midirender.cpp pruefen
    Step-Bereich, die Steps 1/5 und die Off-zu-On-Zuordnung.

## Runde 18 (Mehrere Zyklen aufnehmen und speichern)

89. **Aufnahme als Take statt Muster (ADR 0010)** - Der Recorder zaehlt
    Zyklen slotbasiert ueber `StepEngine::nextSlotIndex()` (ein Zyklus =
    `activeCount` Step-Slots, richtungsunabhaengig), startet an der naechsten
    Step-Grenze und ersetzt bei neuem REC den alten Take. Zielwahl
    unbegrenzt/1/2/4/8 mit Auto-Stop, Live-Anzeige `Zyklus n · Step m/8`
    direkt bei den Recorder-Knoepfen. Der neue SPEICHERN-Knopf schreibt alle
    Zyklen als MIDI (SMF 1, PPQ 480, vier Spuren, Tick 0 = erste Note,
    Abschluss-Offs fuer haengende Noten); STOP speichert nicht mehr
    automatisch. PLAY spielt nur die Aufnahme (Engine stumm, Start bei
    Tick 0). EXPORT/DRAG/WAV/NOTEN bleiben Ein-Zyklus-Exporte aus Parametern
    und sagen das kuenftig im Tooltip; damit ist der Datenverlust behoben,
    dass beim Speichern nur die ersten Steps landeten. Glossar: Zyklus/Aufnahme.

## Runde 19 (GUI-Zoom, Ordner-Reparatur)

90. **GUI-Zoom im Inhalts-Container** - Der direkte `AffineTransform` auf dem
    Editor (wie in v0.1.6) skalierte die Standalone doppelt und schnitt
    Steuerelemente ab. Deshalb liegen alle Controls und das Zeichnen jetzt in
    einem `ContentComponent` mit Basis-Koordinaten (1000x664); nur dieser
    Container wird transformiert, waehrend die Editor-Groesse linear mit dem
    Faktor waechst. Feste Stufen 100/125/150/175/200 %. Mit UI Automation
    geprueft: Fenster 2004→4004 px linear, alle Elemente bei 200 % im
    sichtbaren Bereich, Ruecksetzung auf 100 % sauber.
91. **Repository nach Verzeichnis-Umzug wiederhergestellt** - Die echte
    `.git`-Datenbank war beim Umzug des alten Haupt-Worktrees verloren;
    Wiederherstellung aus `origin/release/v0.1.7-stable` (git init, fetch,
    HEAD/Branches neu), JUCE-Submodule separat nachgezogen. Projektordner
    heisst jetzt `C:\opencode-projekte\Heptachord`.

## Runde 20 (Editor-Fenster und Harmoniestimmen)

92. **Alle vier Stimmen wieder Standard im Standalone** - Der alte Override
    im Processor-Konstruktor setzte h1/h2/h3.enable beim Start auf 0, obwohl
    Parameter-Tabelle, Doku und Factory-Presets "an" vorsehen. Damit spielte
    ein geladenes VST-Instrument (Osirus) nur THRU auf Kanal 1. Der Override
    ist entfernt; die Parameter-Defaults (true) gelten jetzt auch im
    Standalone. Multi-Modus bleibt bestehen (Thru=1, H1=2, H2=3, H3=4);
    das VST erhaelt alle MIDI-Kanaele unverfiltert.
93. **Editor-Fenster nur bei voller Sichtbarkeit wiederherstellen** - Die
    Positionsmerkung speicherte jedes Rect mit beliebiger Ueberschneidung
    der Displays (auch negative Koordinaten) und setzte es ungefrueft
    zurueck; Surge war danach oben links nicht mehr bedienbar. Gemerkt und
    wiederhergestellt wird nur noch, wenn das Fenster komplett im
    `userBounds` eines Displays liegt - sonst zentrieren. Kein File-Persist,
    kein zusaetzlicher Reset-Knopf.
94. **Kanal-Diagnose (`HEPTACHORD_AUTO_CHANNELS`)** - Es wird nacheinander
    nur eine Stimme aktiviert und der Stereo-Peak gemessen. Ergebnis:
    OsTIrus reagiert auf alle vier Kanaele (Peaks 0.55/0.36/0.03/0.01),
    Surge XT auf 1-3, Vital auf 1/2/4. Osirus liefert in einer frischen
    Instanz keinen Peak (vermutlich kein Default-Patch); das ist kein
    Routing-Problem, da der Host die Kanaele 1-4 unverfiltert sendet
    (Recorder-MIDI: `{1:18, 2:6, 3:6, 4:6}`). Der Peak-Messer ist nur
    Diagnose, nicht Teil der GUI.
95. **Release v0.1.7 und Aufraeumung** - `main` auf den finalen Stand
    (`53144c2`) gesetzt, alter leerer Ordner `heptachord-v014` bleibt nur
    wegen eines Prozess-Locks. Release-ZIP `Heptachord-0.1.7-win.zip`
    (5,4 MB, SHA-256 `1A6731BF...A9556`) gebaut und in CHANGELOG/README
    verankert (ZIP liegt in `release/`, gitignored). Der damalige SHA ist
    ueberholt; Stand 27.11.2026 siehe Entscheidung 103.
96. **Osirus-Stille ist pluginseitig** - Zusaetzlich geprueft: Single-Modus
    (alle Stimmen Kanal 1), geoeffneter Editor, MIDI-Programmwechsel 0 und
    der Peak ueber **alle 6 Ausgangskanaele** (0.0002 = Stille). Damit ist
    weder Routing noch Bus-Mapping die Ursache; eine frische Osirus-
    Instanz produziert keinen Ton. Kein Host-Fix moeglich — Beobachtung
    bleibt dokumentiert, kein Blocklist-Eintrag (Plugin crasht nicht).

## Runde 21 (Dateinamen und Drag)

97. **Einheitlicher Dateiname mit Zeitstempel, Grundton, Skala, BPM** -
    Alle Vorschlaege (EXPORT, WAV, NOTEN, DRAG-Temp und SPEICHERN) nutzen
    jetzt `Heptachord_<Zeitstempel>_<Grundton>_<Skala>_<BPM>.<ext>`
    bzw. `Heptachord_Aufnahme_<Zeitstempel>_<Grundton>_<Skala>_<BPM>.mid`.
    BPM als ganze Zahl, Zeitstempel `%Y%m%d_%H%M%S`, ASCII-Slug wie bisher.
    Die Rate fiel aus dem Namen heraus (war zuvor drin); der User-Wunsch
    nennt explizit nur Zeitstempel, Grundton, Skala und BPM. Tests pruefen
    Praefix/Suffix und Laenge statt eines festen Namens (Zeitstempel dynamisch).
    „Tonart" wird nicht als neues Domänenkonzept eingefuehrt: Grundton und
    Skala bleiben getrennte Begriffe laut Glossar.
98. **Zweiter Drag-Knopf „DRAG REC"** - DRAG bleibt der Ein-Zyklus-Export
    aus Parametern (Entscheidung 89). Der neue Knopf zieht die komplette
    aufgenommene Aufnahme (alle Zyklen) als temporaere `.mid`-Datei aus
    `<temp>/Heptachord/` und ist nur bei vorhandener Aufnahme aktiv.
    Ein Drag des VST-Plugins wird **nicht** umgesetzt: JUCE koennte eine
    Datei zwar ziehen, aber eine DAW uebernimmt damit kein Plugin (Scanner
    statt Drag), und `m_instrumentFiles` enthaelt das externe Instrument,
    nicht Heptachords eigenes Plugin. Stattdessen Doku-Klarstellung.

## Runde 22 (VST-Info im Drag-Namen)

99. **VST-Name und Patch im gedraggten Dateinamen** - Nur die per DRAG bzw.
    DRAG REC erzeugten temporaeren `.mid`-Namen werden um die Info des
    geladenen VSTs ergaenzt: `Heptachord_<stamp>_<Grundton>_<Skala>_<BPM>
    _<VST-Name>[_<Patch>].mid`. `Instrument::patchName()` liefert sie ueber
    JUCEs `getCurrentProgram()`/`getProgramName()` zum Drag-Zeitpunkt;
    generische Namen (Init, Default, Program 1, …) werden ausgelassen.
    Beim internen Synth entfallen beide Teile. Uebrige Exportpfade
    (SPEICHERN/EXPORT/WAV/NOTEN) behalten das Schema aus Entscheidung 97.
    Glossar: neuer Begriff **VST-Patch**, getrennt von Heptachords **Preset**.

## Runde 23 (VST3-Ordner)

100. **Merkt sich den letzten VST3-Ordner** - Der Lade-Dialog startete bisher
    immer in `C:/Program Files/Common Files/VST3` (Fallback Desktop). Er kann
    zwar beliebig navigieren (JUCE-FileChooser: initial directory only), aber
    der Ordner wurde nicht gemerkt. Jetzt wird bei erfolgreichem Laden die
    Elternverzeichnis des Plugins in einer JUCE-`PropertiesFile`
    (`<userAppData>/Blakkmoon Audio/heptachord.ini`, Key `lastVst3Folder`)
    gespeichert und beim naechsten Oeffnen als Startordner verwendet.
    Nur dieser Dialog nutzt den gemerkten Ordner; Export-Dialoge starten
    weiter auf dem Desktop. Keine Suchpfade/Plugin-Scanner-Integration.
101. **Analog Lab 3 bietet keine JUCE-Programme** - Die Diagnose meldet
    `getNumPrograms() = 0`, `getCurrentProgram() = 0`, leerer Patch-Name;
    MIDI-Programmwechsel 0/1/2/10/50 und geoeffneter Editor bleiben stumm
    (Peak 0.0000). Ein Default-Patch kann deshalb **nicht** ueber die
    Programm-API oder MIDI-Programmwechsel vorgegeben werden. Das Patch muss
    im Plugin-Editor selbst gewaehlt werden (oder ueber einen noch nicht
    existierenden Import des Plugin-State).

## Runde 24 (Technische Schulden)

102. **Debug-Logging wirklich opt-in** - Zwei Stellen in
    `src/plugin/InstrumentHost.cpp` (Bus-Status und LOAD-Status nach
    `prepareToPlay`) schrieben unbedingt in den hartcodierten Pfad
    `C:/Users/zichosch.thomas/AppData/Local/Temp/opencode/dbg_audio.txt`.
    Damit war die fruehere Aussage "kein Default-Write" nicht ganz wahr.
    Beide Writes jetzt ueber `vstLog()` / `vstDebugEnabled()` (nur bei
    `HEPTACHORD_VST_DEBUG=1`); Ziel weiterhin `debugLogFile()` unter
    `<temp>/opencode`, kein benutzerspezifischer Pfad mehr im Code.
103. **Release-ZIP aktualisiert** - Das alte Artefakt (19.11., 5.682.949
    Bytes) enthielt weder DRAG REC, noch das neue Dateinamen-Schema, noch den
    gemerkten VST3-Ordner. Neuer Build aus dem aktuellen Release-Stand
    (Standalone-EXE byte-identisch mit dem Build), 102 Dateien inklusive 96
    Presets, 5.698.236 Bytes, SHA-256
    `701BC61B645E92872F24128B3EA4582FCAB209A096C8C23CE5437C0AB5E1DEB4`.
    Wegen der Selbstreferenz (Doku liegt im ZIP) wurde die SHA-Zeile vor dem
    Packen neutralisiert und danach in CHANGELOG *und* README eingetragen.
    Die Assertion-Zahl im CHANGELOG auf 15766 korrigiert. ZIP weiterhin
    gitignored, kein Release-Tag.

## Runde 25 (Grilling: Pentatonik, Notenanzeige, Piano-Roll)

104. **Pentatonik als zwei Stufentabellen** - Entscheidung im ADR 0011
    (`docs/adr/0011-pentatonik-als-stufentabellen.md`). Gradmenge innerhalb
    der Dur-/Moll-Tabelle (Weggang 4./7. bzw. 2./6. Stufe):
    "Pentatonik Dur" = {0,2,4,7,9}, "Pentatonik Moll" = {0,3,5,7,10}.
105. **Choice-Platzierung** - Beide Skalen als neue Choices **angehaengt**
    (Index 8/9, `kNumScales` 8 -> 10). Indices 0-7 unveraendert -> 96
    Factory-Presets und alle bestehenden Presets bleiben gueltig ohne
    Migration; `schemaVersion` bleibt 1. Nur choice-Range 0-9 in
    `parameters.toml` + Golden-File `tests/parameter_ids.txt` neu.
    Labels "Pentatonik Dur"/"Pentatonik Moll" in allen drei
    Bezeichnungsmoden konstant (kein Notenname beteiligt).
106. **Semantik der Aufnahme** - Die generierte Harmonie (Thru + H1-H3)
    erzeugt bei gewaehlter Pentatonik ausschliesslich Toen dieser Tabelle;
    REC, MIDI-Export und NOTEN-Export spiegeln das ohne eigenen Filter
    (Planung laeuft ueber die Stufentabelle). Akzeptanzkriterien
    T21/T22 (Plan 3.5, verifiziert 3.5.1).
107. **Grad-Raum bei Pentatonik: Oktave = 5 Stufen** - `degreeToSemitone`
    nutzt die Tabellengroesse als Gradbasis (`floorDiv(grad, n)`, n = 7
    diatonisch / 5 pentatonisch). Gradabstaende bleiben als Stufenz�hlung
    gueltig, Intervalle verschieben sich bei Pentatonik-Auswahl
    (diatonisch +2 = Terz, pentatonisch +3). Kein Nachfilter -
    Stimmen bleiben per Konstruktion in der Skala.
108. **Notenanzeige (Feature 2)** - Pitch-Tokens mit Oktavnummer
    (MIDI-Standard 60 = C4), z.B. `C4`, `Cis4`, `Eb4`; alle vier Stimmen
    (Thru, H1-H3) je Step in fester Reihenfolge, folgt dem
    Bezeichnungsmodus, ruhende Stimmen zeigen "-". Core liefert eine
    JUCE-freie Token-Funktion (ADR 0007), Anzeige im Editor-Step-Grid.
109. **Piano-Roll-Zeile (Feature 3)** - Feste Zeile unterhalb des
    Step-Grids: aufsteigende Tastatur von links nach rechts, Reichweite
    vom tiefsten zum hoechsten Ton des Zyklus (mind. eine Oktave). Der
    laufende Step hebt die zu drueckenden Tasten der vier Stimmen hervor.
110. **Keine neuen Parameter fuer die Anzeigen** - Features 2/3 sind rein
    darstellend und immer sichtbar; kein Toggle, keine frozen ID
    (Entscheidung 40 bleibt unberuehrt).
111. **Factory-Presets fuer Pentatonik** - +24 (12 Grundtoene x 2
    Pentatonik-Skalen), gesamt 120.
112. **Oktavnummern-Konvention der Tokens** - MIDI-Standard (scientific
    pitch notation): 60 = C4, 48 = C3, 72 = C5. Bereits im Projekt
    praezent (MidiRender `kFallbackNote`, Spec-Konventionen).

**Glossar:** neue Begriffe **Pentatonik**; **Skala** um die beiden
Pentatonik-Tabellen erweitert (Runde 25).

## Runde 26 (Pentatonik-Factory-Presets)

113. **120 Factory-Presets (12 Grundtoene x 10 Skalen)** - Die 24 neuen
    Pentatonik-Presets erhalten eine eigene Datei-Reihe mit Praefix
    `heptachord_pNN_<grundton>_pentatonik_<dur|moll>.heptachord`
    (p01..p24, p-Index = Grundton*2 + Skala-8). Die bestehenden 96
    Dateien (Decision 82, `heptachord_NN_...`) bleiben byte-identisch -
    keine Umbenennung, keine Migration. Das Praefix sortiert hinter allen
    Ziffern, sodass die lexicographische Sortierung von `Preset::
    factoryPresets()` die chromatische Reihenfolge korrekt haelt
    (gemischt zweistellige/dreistellige Nummern wuerden sortieren
    durcheinander). Charakter-Muster: Pentatonik Dur = offen/weit
    (PingPong-Pendel, laengere Gates, Step 8 Rest), Pentatonik Moll =
    Swing/bluesy (Akzente Aussensteps, Step 4 Rest, Step 6 Hold).
    Tests: 96er-Matrix + 24er-Erweiterung, Namen (C/H), 120 Presets
    valide. Doku (README, Spec, Android-Plan) auf 120 aktualisiert.

## Runde 27 (UI: Notenanzeige + Piano-Roll-Zeile, Features 2/3)

114. **UI-Erweiterung um Notenzeile und Piano-Roll-Zeile** (M3, Plan §4/§5) -
    Zwei sichtbare Ergaenzungen, keine neuen Parameter (Entscheidung 110 bleibt
    unberuehrt):
    - **Feature 2 (Notenanzeige):** Jede Step-Spalte zeigt unter der
      Stimmenmaske vier Zeilen (Thru, H1, H2, H3) mit dem Pitch-Token
      (notenames::noteToken, MIDI 60 = C4, folgt dem Bezeichnungsmodus;
      Ruhestimmen tragen "--"). Laufender Step hervorgehoben.
    - **Feature 3 (Piano-Roll):** Feste Zeile unter dem Grid mit aufsteigender
      Tastatur (gleich breite Zellen, Schwarz-/Weisston-Kodierung) vom tiefsten
      zum hoechsten Ton des Zyklus (mindestens eine Oktave, 0...127 geklemmt);
      der laufende Step hebt die zu drueckenden Tasten der vier Stimmen
      (highlightYellow) hervor; Beschriftung mit demselben Pitch-Token.
    - **Fensterhoehe 664 -> 780** (Entscheidung 70 aktualisiert), damit beides
      ohne Kompromisse lesbar bleibt; Zoom transformiert den Inhalts-Container
      unveraendert. Android-Plan entsprechend aktualisiert.
    - **Core:** notedisplay::stepVoices / pianoRollRange (JUCE-frei, ADR 0007)
      sowie voicePitchFor (aus StepPlanner extrahiert, gemeinsame Regel fuer
      Signalweg und Anzeige). Tests T26/T27 gruen (160 Testfaelle / 22172
      Assertions). Editor-Repaint bei jeder Parameteraenderung, damit die
      Anzeigen (Grad, Oktave, Offset, Maske, Skala, Grundton, Bezeichnungsmodus)
      nachgezogen werden.

## Runde 28 (Eingangsnote und Klaviatur-Geometrie)

115. **Keyboard-Note aktualisiert die Notenanzeige** - Zwei Ursachen:
    (a) `processBlock` las `m_lastInputNote` aus `midiMessages`, bevor die
    Keyboard-Noten aus `m_keyboardMidi` eingemischt wurden; die Bridge sah
    sie, die Anzeige nicht. (b) Jeder Block ohne Note-On setzte den Wert
    wieder auf 0, wodurch eine kurze Tap-Note sofort verschwand. Neue
    Free-Funktion `mergeKeyboardAndFindInputNote()` in
    `src/plugin/KeyboardInput.*`: erst mergen, dann scannen, und ein
    Block ohne Note-On behaelt den gelatchten Wert (Glossar: Latch).
    Catch2-Regressionstest in `tests/test_keyboardinput.cpp`; Auto-Test-Sonde
    vor dem Fix `lastInputNote=0`, danach `60`. Kein neues Parameter.
116. **Piano-Roll mit echter Klaviatur-Geometrie** - Der 60px-Streifen
    zeichnete bisher gleich breite Halbton-Zellen. Neue Zeichenlogik nur im
    Editor: `keyboardKeyRange()` erweitert den notenabgeleiteten Bereich auf
    Oktavengrenzen (C..H), begrenzt ihn auf eine bzw. zwei Oktaven und
    zentriert ihn um die Eingangsnote. Weisse Tasten in voller Breite,
    schwarze Tasten 60% Breite / 60% Hoehe ueber den Grenzen, gezeichnet
    nach den weissen. Der JUCE-freie Core (`pianoRollRange`) bleibt
    unveraendert. Keine Maus-Interaktion (Q4=A).
117. **Auch schwarze Tasten beschriftet** - Die schwarzen Tasten tragen
    dasselbe Pitch-Token wie die weissen (Bezeichnungsmodus); die gelbe
    Hervorhebung der aktiven Stimmen bleibt erhalten.
118. **Release-ZIP erneut gebaut** - Der Stand enthaelt jetzt 120 Presets
    (96 diatonisch + 24 Pentatonik), 126 Dateien, 5.726.865 Bytes, SHA-256
    `D6AB8913C61ECB9329B2B68E08C4E70FAC632D2AAA4F5F73F88518C7C24FE2DF`.
    Wie in 103 wurde die SHA-Zeile vor dem Packen neutralisiert und danach
    in CHANGELOG und README eingetragen. Der SHA aus 103 ist damit ueberholt.

## Runde 29 (Preset-Auswahl)

119. **Preset-Auswahl ohne Grundton** - Die Combo zeigte "C Dur", "Cis Dur",
    ... — 12 Eintraege pro Charakter, obwohl der Grundton global in der
    Global-Sektion gewaehlt wird und das Charakter-Muster pro Skala
    identisch ist (Test "Charakter-Pattern ist pro Skala identisch").
    Neu: pro Skala genau ein Eintrag, Label = reiner Skalenname (ohne
    Grundton). `applyPreset()` ueberspringt `id_root` (wie schon `id_reset`
    und `id_names_mode`): Preset-Wechsel aendert den Grundton nicht.
    Zusatz-Presets aus Fremdquellen (nicht `heptachord_*`) behalten ihren
    Autor-Namen und werden nicht dedupliziert.
120. **Preset-Combo sichtbar und rechts platziert** - Der `presetBox` war
    nie zu `m_content` hinzugefuegt (nur `combos.add`), dadurch unbenutzbar.
    Jetzt `addAndMakeVisible`. `layoutHeader` reserviert Platz fuer
    unsichtbare Combo-Buttons (namesBox) nicht mehr, dadurch rueckt die
    Preset-Combo von x~384 auf x~524 und ueberdeckt den Untertitel
    "... Clock: intern 120 BPM" nicht mehr.
121. **Release-ZIP nur mit Factory-Presets; README ohne Hash-Doppelei** -
    Das Packaging-Skript kopierte `presets/*.heptachord` und haette damit
    lokal nachgebaute Zusatz-Presets (100 Stueck) mit in ein verteilbares
    Artefakt genommen. Jetzt explizit nur `heptachord_*.heptachord` — das
    ZIP enthaelt damit stets genau die 120 Factory-Presets. Zusatz-Presets
    bleiben reine Entwickler-Localia. Da `README.md` selbst im ZIP liegt,
    fuehrt es den ZIP-Hash nicht mehr einzeln, sondern verweist nur auf
    `CHANGELOG.md`; die SHA steht damit an genau einer Stelle.
122. **ZIP-Artefaktname hinter Branch-Realitaet** - Seit dem Pentatonik-Merge
    (`6f81f99`) enthaelt `Heptachord-0.1.7-win.zip` auch v0.1.8-Arbeit: der
    Name folgt `CMake VERSION 0.1.7`, einen `v0.1.7`-Tag gibt es nicht, und
    Verteilvertrag ist der Branch `release/v0.1.7-stable`. Bewusst so
    belassen, bis v0.1.8 faktisch abgenommen wird; dann Version, Tag und
    Artefaktname gemeinsam anheben.

## Runde 30 (Klaviatur-Realitaet, leere Combos, VST2)

123. **Piano-Roll als echte Klaviatur (3D)** - Weisse Tasten mit vertikalem
    Verlauf (hell oben, ca. 20 % dunkler unten), schwarze Tasten 58 % Breite
    / 62 % Hoehe ueber den Weiss-Grenzen, harter 2-px-Schatten nach
    rechts/unten und 1 px Glanzkante oben, 1 px Fuge. Aktive Tasten:
    gelber Verlauf + 2 px tiefer gesetzt (Gedrück-Effekt). Duenne
    Oktavgrenze am jeweiligen C. Beschriftung (Q2=A, Q9=A): Schriftfarbe
    folgt der Tastenfarbe - dunkel auf weissen, hell
    (`text()`) auf schwarzen Tasten, schwarze in 7 pt; C traegt die
    Oktavnummer (`noteToken`, z. B. „C4“), alle anderen nur den Tonnamen
    (`rootDisplayLabel`). Realisiert mit `juce::ColourGradient` - JUCE 9.0.5
    hat **kein** `juce::LinearGradient` (belegt:
    `extern/JUCE/modules/juce_graphics/colour/` fuehrt nur
    `juce_ColourGradient.h` und `juce_TwoPointConicalGradient.h`).
    Live-Gradienten statt ImageView-Cache (Q7=A): die Zone ist ~900x60 px,
    der Repaint war bereits vorhanden.
124. **Combos setzen ihre Auswahl aus dem Parameterwert** - Grundton- und
    Skala-Combo waren beim Start leer (`Idx=-1`), obwohl beide Parameter den
    Default 0 haben. Ursache: `addChoice` erzeugt den
    `ComboBoxAttachment`, die Items aber erst spaeter ueber
    `refreshChoiceItems` entstehen; der Anhang konnte nichts auswehlen, und
    die Funktion bekam als „vorherige Auswahl“ -1 zurück. Jetzt übergibt
    `refreshChoiceItems` einen `fallbackIndex`, und der Editor liest ihn ueber
    `parameterChoiceIndex()` aus dem APVTS. Verifikation per UI Automation:
    Grundton „C“, Skala „Lydisch“ (gesetzter Zustand), Step-Modi „Play“.
    Nebenbefund: die acht Step-Modus-Combos hatten **ueberhaupt keine
    Items** (der Attachment fuellt sie laut
    `juce_ParameterAttachments.h` nicht) — Play/Hold/Rest/Ratchet war im UI
    nicht waehlbar, bestand seit v0.1.4 und steckte auch im ausgelieferten
    ZIP. Werden jetzt aus `params::kChoices39` befuellt.
125. **VST2-Hosting zurueckgestellt** - Technisch moeglich, aber auf diesem
    Rechner ohne Wert und ohne Testmaterial:
    (a) JUCE 9.0.5 braucht nur zwei Header
        (`<pluginterfaces/vst2.x/aeffect.h>`, `aeffectx.h`, belegt in
        `juce_VSTPluginFormatImpl.h:61-62`); das SDK ist nirgends im Repo
        (Submodul enthaelt nur VST3_SDK 3.8.0/MIT und LV2_SDK).
    (b) Noetig waeren `juce_set_vst2_sdk_path(...)` vor den Zielen +
        `JUCE_PLUGINHOST_VST=1` per `target_compile_definitions` (CMake setzt
        das Flag nicht) + Anpassung von `InstrumentHost.cpp:229`, das den
        Formatnamen hart auf `"VST3"` vergleicht, + Picker-Filter
        `PluginEditor.cpp:922` ("*.vst3").
    (c) Rechtlich: Steinberg hat das VST2.4-SDK seit Okt. 2018 eingestellt;
        Weitergabe untersagt - und zwar laut Lizenztext der Header selbst
        („This Software Development Kit may not be distributed in parts or its
        entirety without prior written agreement by Steinberg“). damit ist
        keine dieser Quellen als Repo-Inhalt tauglich — siehe Entscheidung 126.
    (d) Praktisch: **keine** VST2-.dll auf diesem System (Program Files\VST,
        Common Files\VST2, %APPDATA%\VST, Registry: alle leer) und 32-Bit-
        VST2 kann ein 64-Bit-Heptachord grundsätzlich nicht laden. Ohne
        Testmaterial waere die Funktion unbeweisbar, ihr Ausfallbild
        (ABI-Bruch) ein App-Crash wie beim Reason-Rack.
    Deshalb: keine Umsetzung, nur diese Notiz.

126. **Eignungspruefung Xaymar/vst2sdk (Clean-Room) fuer unser VST2-Hosting** -
    Lizenz technisch einwandfrei (BSD-3-Clause, header-only, seit 2020, letzter
    Push 2026-05, 148 Stars, keine Releases - nur git), aber **kein Drop-in**
    fuer JUCE 9.0.5. Nachgemessen an den vier Host-Quellen
    (`juce_VSTPluginFormatImpl.h`, `juce_VSTCommon.h`, `juce_VSTMidiEventList.h`,
    `juce_VSTPluginFormat.cpp`):
    - Pfad: JUCE erwartet exakt `<pluginterfaces/vst2.x/aeffect.h>` und
      `<.../aeffectx.h>` (Impl:61-62). Das Repo liefert nur
      `include/vst.h`, `include/vst.hpp`, `include/cvst`.
    - Namespace: JUCE wickelt die Includes in `namespace Vst2 { struct AEffect;
      #include ... }` und schreibt `Vst2::AEffect`, `Vst2::effProcessEvents`,
      `Vst2::VstEvents`, `Vst2::VstTimeInfo`, `Vst2::VstInt32`. `vst.h` fuehrt
      0 namespace-Deklarationen und eigene Namen (`vst_effect_t`,
      `VST_EFFECT_OPCODE_*`, `VST_HOST_OPCODE_*`).
    - Identifier-Abgleich: von **158** vom Host verwendeten SDK-Kennungen sind
      im Clean-Room-Header nur **1** gleich benannt - **157 fehlen**.
    - Felder: JUCE nutzt `magic`, `dispatcher`, `setParameter`, `getParameter`,
      `resvd2`, `object`, `numInputs`, `numOutputs`; das SDK benennt sie
      `magic_number`, `control`, `set_parameter`, `get_parameter`,
      `_unknown_02/03`, `effect_internal`/`host_internal`, `num_inputs/outputs`.
    - Kritisch: JUCE ruft `processReplacing` und `processDoubleReplacing`
      **namentlich** auf (Impl:2482/2500). Der Clean-Room-Struct parkt den
      VST2.4-Schwanz als `uint8_t _unknown[56]` - diese Slots gibt es dort
      nicht als Felder. Ein Adapter muesste Offset-Annahmen treiben; falsch
      gemappt sind es Laufzeitfehler (Sprung ins Nichts) - genau das
      Ausfallbild, das beim Reason-Rack zu ADR 0009 zwang.
    - Opcodes/Werte passen dagegen (0x00 initialize, 0x01 destroy,
      0x02 setProgram, 0x03 getProgram . . .), teils mit Alias-Namen.
    - DPF-Referenz richtig einordnen: DPF vendoriert
      `distrho/src/xaymar-vst2/vst.h` in `DistrhoPluginVST2.cpp`, also fuer den
      **Bau** von VST2-Plugins, nicht fuer das **Hosten**. Belegt daher nicht,
      dass ein JUCE-Host damit läuft.
127. **Quellenlage fuer die beiden ABI-Header (gemessen 30.11.2026)** - Die
    Frage "gibt es nutzbare Quellen?" ist mit **ja, aber nicht als
    Repo-Inhalt** beantwortet:
    - `download.steinberg.net/sdk_downloads/vstsdk3612_03_12_2018_build_67.zip`
      ist **offiziell noch ladbare** (HTTP 206, 93.933.938 Bytes). Es enthaelt
      aber nur die Wrapper (`public.sdk/source/vst2.x/audioeffect{,x}.h/.cpp`,
      `aeffeditor.h`, `vstplugmain.cpp`) - **keine** `aeffect.h`/`aeffectx.h`
      (0 Namens-Treffer im Archiv, kein `pluginterfaces/vst2.x`). Die Wrapper
      binden ihrerseits `#include "pluginterfaces/vst2.x/aeffect.h"` ein,
      referenzieren also fehlende Dateien.
    - Die von JUCE empfohlene Version `vstsdk3610_11_06_2018_build_37.zip` wie
      auch 3.6.8/3.6.7/`vstsdk2.4.zip`: **HTTP 403**, nicht mehr verfuegbar.
    - Steinbergs GitHub: `vst3sdk` ist ein Submodul-Aggregator (13 Top-Eintraege);
      im Teil-Repo `vst3_pluginterfaces` existiert `vst2.x` auf master und in
      allen Tags v3.7.1-v3.8.1 **nicht** mehr (raw 404, Baum 70-73 Pfade,
      0 VST2-Treffer).
    - **Fund im Git-Verlauf**: JUCEs Entfernungs-Commit
        `a3566b8` ("Removed the embedded VST2 SDK") loescht exakt
        `modules/juce_audio_processors/format_types/VST3_SDK/pluginterfaces/vst2.x/`
        `{aeffect.h, aeffectx.h, vstfxstore.h}` und der oeffentliche Patch
        enthaelt den vollstaendigen Geloeschten Inhalt (rekonstruiert:
        aeffect.h 18.550 Zeichen/391 Zeilen, aeffectx.h 65.086 Zeichen).
        In den JUCE-Tags 5.0.0-7.0.0 sind die Dateien nicht per raw ladbar,
        weil `VST3_SDK` dort Submodul war (deshalb alle raw-404).
    - **Lizenz der Header selbst** (waortlich aus dem rekonstruierten
      aeffect.h, "(c) 2018 Steinberg"): „This Software Development Kit **may
      not be distributed in parts or its entirety** without prior written
      agreement by Steinberg Media Technologies GmbH." sowie „This SDK **must
      not be used to re-engineer or manipulate** any technology used in any
      Steinberg or Third-party application . . . unless permitted by law."
      -> **Weitergabe untersagt**: in unser oeffentliches GitHub-Repo darf
      keine dieser Kopien wandern; nutzbar nur als **lokaler, gitignierter**
      SDK-Pfad. Die Re-Engine-Klausel steht zusaetzlich im Spannungsverhaeltnis
      zum Clean-Room-Ansatz (126); rechtliche Bewertung gehoert zu einem/der
      Anwaeltin, nicht in dieses Log.
    - Gegenprobe: die echten Header bestaetigen genau die ABI-Form, die JUCE
      braucht - `struct AEffect` mit `magic`, `dispatcher`, `process`,
      `setParameter`, `getParameter`, `numPrograms/Params/Inputs/Outputs`,
      `flags`, `resvd1/resvd2`, `initialDelay`, `object`, `user`, `uniqueID`,
      `version`, **`processReplacing`**, **`processDoubleReplacing`**,
      `future[56]`; `aeffectx.h` mit `VstEvents`, `VstMidiEvent`, `VstTimeInfo`,
      `VstSpeakerArrangement`, `VstPinProperties`.

## Runde 31 (Metronom + UI-Trennung Zyklus/Live)

128. **Zyklus-Export und Live-Aufnahme optisch trennen** - Die Steps-Titelzeile
    enthielt bisher alle Knöpfe gemischt. Neu: links `EXPORT · DRAG · WAV · NOTEN`
    (Zyklus-Export, rendert aus dem Step-Plan, `renderCycle`), rechts
    `REC · PLAY · STOP · CLEAR · SPEICHERN · DRAG REC · Ziel` (Live-Aufnahme,
    schreibt echte gespielte Ticks). `DRAG REC` wurde nach `SPEICHERN` gezogen,
    eine 1px-Trennlinie in `paint()` markiert die Grenze. Das Statuslabel
    trägt nun das Präfix `AUFNAHME · `, alle Tooltails der Gruppe erhalten
    Präfixe `Zyklus-Export:` / `Live-Aufnahme:`. Betroffen: `PluginEditor.cpp`
    (`resized`, `paint`, Tooltip-Texte, `updateRecordingStatus`). Keine
    Code-Logik-Änderung, nur Layout/Bezeichnung.

129. **Zuschaltbares Metronom + 4-to-the-floor-Rhythmusgruppe (nur Standalone)**
    - **Core:** `Metronome.h/cpp` (ADR 0007: JUCE-frei). Vier monophone Stimmen
      (Klick, Kick, HiHat) rendern sample-genau in `processBlock` additiv in
      den Ausgabepuffer. Klick: 30 ms Sine 1000 Hz, Akzent auf Takt 1/3 (0.60
      Pegel vs. 0.30). Kick: 70 ms Sine-Sweep 110→45 Hz, 0.55 Pegel. HiHat:
      150 ms Hochpass-Rauschen, 0.22 Pegel. Sync via `HostTimeline.ppqPosition`:
      erster Trigger auf dem naechsten Viertel nach Transport-Start, dann
      streng raster-basiert. Stopp schneidet laufende Ausklaenge hart ab.
    - **Processor:** `m_metronome`, `m_metronomeFlags` (Bit 0/1/2/3), `setMetronome`
      (atomar vom UI-Thread). Nur Standalone, VST3 bleibt still (ADR 0001).
    - **Editor:** drei `ToggleButton` rechts in der GLOBAL-Titelzeile
      (Entscheidung 129): `Klick` / `Kick` / `HiHat`, Default aus. Zustand
      ist reine Laufzeit (kein Parameter, kein Preset, ID-Freeze ADR 0003
      unberührt). Catch2-Tests: `test_metronome.cpp` (Stillstand, Viertel,
      Akzent 1/3, Kick/HiHat-Position, Start-Mitte-Takt, Block-Invarianz).
    - **Verifikation:** Auto-Test-Sonde `HEPTACHORD_AUTO_METRONOM=1` zeigte
      `peak_on=1.2180`, `peak_off=0.0000` (harter Stopp). Sonde nach Build
      wieder entfernt.
