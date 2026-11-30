# Backlog — Heptachord

Offene Aufgaben und Ideen. Entscheidungen stehen in `docs/entscheidungen.md`.

## Offen

- [x] Piano-Roll mit Klaviatur-Geometrie (Oktavengrenzen, schmale erhöhte
      schwarze Tasten, alle beschriftet) — Entscheidungen 115–117
- [x] Keyboard-Note aktualisiert THRU/H1/H2/H3 und Piano-Roll nicht: Reihenfolge
      Merge/Scan und Latch der Eingangsnote korrigiert, Catch2-Test grün

- [ ] "Skala zwei mal auswaehlbar" — klaeren, welche ComboBox entfernt werden soll
- [ ] Richtung aus oberster Zeile entfernen (Position klaeren)
- [x] main-Branch bereinigt: lokales `main` auf den stabilen Stand
      (Final-Commit `66abbe4`) gesetzt; alter crashender Stand ist weg,
      `origin/main` bewusst unveraendert
- [ ] VST-Durchprobierung (tools/test_all_vsts.ps1): verbleibende problemfaellige Plugins klaeren —
  HANG "Saturation Knob" (Editor/Lizenz-Dialog?), LOAD_FAIL "LANDR Samples",
  SongEngine (kein Sound) noch offen.
  Geprueft (Kanal-Probe, Peak ueber alle Ausgangskanaele): **DX7 V und OB-Xd 3
  spielen auf allen vier Kanaelen** (Peaks 0.37/0.23/0.13/0.12 bzw.
  0.19/0.19/0.18/0.18) — kein Host-Problem. **Analog Lab 3 bleibt auch mit
  geoeffnetem Editor und Programmwechsel 0/1/2/10/50 stumm** (0.0000) —
  pluginseitig, kein Default-Patch. Diagnose: `getNumPrograms() = 0`, d. h.
  weder JUCE-Programm-API noch MIDI-Programmwechsel koennen ein Patch setzen;
  Patch muss im Plugin-Editor gewaehlt werden (Entscheidung 101).
- [ ] Effekt-VSTs (ValhallaSupermassive, Wider, Inner Pitch, LANDR Mastering/Stems, Fracture)
  bringen als Instrument keinen Sound — erwartet; nur relevant, wenn Effekt-Support gewuenscht
- [ ] Reason Rack Plugin.vst3: Blocklist entfernen, sobald ein Hersteller-Update den pluginseitigen
  Absturz (AV in processBlock) nachweislich behebt (ADR 0009)
- [ ] VST2-Plugins laden: zurueckgestellt (Entscheidungen 125-127). Noetig waeren
  `juce_set_vst2_sdk_path(...)` + `JUCE_PLUGINHOST_VST=1` + `InstrumentHost.cpp:229`
  (vergleicht den Formatnamen hart auf "VST3") + Picker-Filter "*.vst3" -> "*.vst3;*.dll".
  Quellen fuer die zwei ABI-Header sind gemessen (127): Steinbergs Archiv
  `vstsdk3612_03_12_2018_build_67.zip` ist noch ladebar (93,9 MB), enthaelt aber nur die
  Wrapper, nicht `aeffect.h`/`aeffectx.h`; die von JUCE empfohlene 3610 ist 403;
  Steinbergs GitHub-Repos fuehren kein `vst2.x` mehr; vollstaendig stecken die Header
  nur noch im Loesch-Patch `a3566b8` aus JUCEs Git-Verlauf. Alle Kopien tragen das
  distributionsverbot des Steinberg-Lizenztextes und sind damit nur als lokaler,
  gitignierter Pfad nutzbar. Clean-Room-Alternative ungeeignet (157 von 158
  Identifier anders benannt, Funktions-Slots als `_unknown[56]`; Entscheidung 126).
  Auf diesem Rechner gibt es zudem keine VST2-.dll, und 32-Bit-VST2 kann ein
  64-Bit-Host nicht laden - ohne Testmaterial unbeweisbar.

## Erledigt

- [x] GUI-Zoom (100/125/150/175/200 %) — Inhalts-Container mit Transform;
      Editor-Groesse waechst linear, alle Controls bleiben im sichtbaren Bereich
      (per UI Automation bei 100–200 % geprueft, Entscheidung 90)
- [x] INSTRUMENT-Panel im Global-Bereich (Port aus v0.1.6), Editor-Fenster
      merkt Groesse/Position, EDITOR-Knopf als Toggle mit Rueckmeldung
- [x] Release-Doku CHANGELOG/README auf v0.1.7 nachgezogen; stabiler Stand
      als `release/v0.1.7-stable` auf den Remote gepusht (origin/main unveraendert)
- [x] NOTEN-Export (MIDI + Text): ein Speichern-Dialog fuer beide Dateien,
      Text mit konsistenter Step-Spalte (1-basiert, Off gehoert zum On), Tests in test_midirender.cpp
- [x] Aufnahme ueber mehrere Zyklen als Take: slotbasierte Zykluszaehlung,
      Zielwahl 1/2/4/8/unbegrenzt, Live-Anzeige Zyklus/Step, eigener
      SPEICHERN-Knopf (alle Zyklen, Tick 0, Abschluss-Offs), PLAY isoliert;
      Catch2-Tests + Recorder-Auto-Test (ADR 0010, Entscheidung 89)
- [x] VST3 Multi-Bus-Scratchpuffer + sicherer Instrumentwechsel (Mutex/prepare vor Veroeffentlichung):
      Osirus, OsTIrus, Vavra, Xenia, NodalRed2x, FabFilter Pro-Q 4 im Auto-Test stabil
      (Laden, Editor open/close/reopen, Wechsel, Noten), vgl. ADR 0008
- [x] Reason Rack Plugin.vst3 als inkompatible Version blockiert (klare Meldung, kein Load/Crash),
      pluginseitiger Absturz in processBlock, vgl. ADR 0009
- [x] Debug-Logging (dbg_audio.txt) auf Diagnose/Auto-Test begrenzt (opt-in per
      HEPTACHORD_VST_DEBUG/HEPTACHORD_AUTO_VST), kein Default-Write im Normalbetrieb
      — 27.11.: die letzten beiden unbedingten Writes mit hartcodiertem
      `C:/Users/zichosch.thomas/...` in InstrumentHost.cpp auf `vstLog()`
      umgestellt (Entscheidung 102)
- [x] Release-ZIP `Heptachord-0.1.7-win.zip` aus aktuellem Stand neu gebaut
      (96 Presets, EXE byte-identisch mit Build), SHA-256 in CHANGELOG/README
      aktualisiert; Assertion-Zahl 15766 korrigiert (Entscheidung 103)
- [x] VST-Durchprobierung aller 39 VST3 im System (tools/test_all_vsts.ps1) — 15 klingen,
      7 pluginseitige Crashes, 1 HANG, 1 LOAD_FAIL, Rest sauber ohne Sound (Effekte/MIDI-Tools erwartet)
- [x] Surge XT nachgetestet (Pfad "Surge Synth Team") — klingt (peak 0.337), alles OK
- [x] Instrument-Wechsel VST <-> interner Synth (ComboBox) + VST-Editor zweites Mal oeffnen
- [x] 5 Welthit-MIDIs + README/DOCX in midi-progressions-20251006/5-Welthits/
- [x] VST3-Loading mit VITAL getestet — klingt (peakAfter ~0.53, Auto-Test)
- [x] VST3 Ausgabe-Bus-Fix (outCh=0, nicht kDefaultActive) + echte Device-Rate beim Instrument-Wechsel
- [x] Auto-Test-Modus HEPTACHORD_AUTO_VST (laedt VST3, spielt Note, beendet sich)
- [x] VITAL Editor als eigenes Fenster mit Titelleiste/Schliessen-Button
- [x] VITAL MIDI-Routing (processBlock mit MIDI-Eingabe + prepareToPlay)
- [x] Gelbe Step-Markierung (v0.1.7)
- [x] 6 Richtungsmodi (Pendel I/II, Brownian)
- [x] VST3-Instrument-Loading im Standalone
- [x] Tempo-Parameter (30-300 BPM)
- [x] currentStepIndex-Crash-Fix
- [x] VST3-Loading-Fix (addDefaultFormatsToManager)
- [x] Export-Buttons vergroessert
- [x] Richtung/Rate/Output ComboBoxes befuellt
- [x] Fokus auf Step 1 beim Start
- [x] h1/h2/h3 wieder standardmaessig aktiv (Entscheidung 92): der alte
      Standalone-Override schaltete sie aus und liess VST-Instrumente wie
      Osirus nur THRU spielen; ersetzt durch die Parameter-Defaults (an)
- [x] Kanal-Diagnose HEPTACHORD_AUTO_CHANNELS: OsTIrus reagiert auf Kanaele
      1-4, Osirus frisch ohne Patch still; Host sendet alle 4 Kanaele
      (Entscheidung 94)