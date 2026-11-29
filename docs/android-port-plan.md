# Heptachord auf Android — Plan und Aufwandschätzung

> **Status: Plan, keine Umsetzung.** Informelles Planungsdokument, kein Teil des
> Release-ZIP und keine Produktzusage. Stand: 2026-11-27.

## 1. Ziel und bestätigte Entscheidungen

Ziel: Heptachord als **Standalone-App für Android-Handy und -Tablet** mit dem
bestehenden musikalischen Kern. Bestätigt (Runde 1, alle „A"):

1. **Keine externen VST3-Instrumente auf Android.** Android kennt kein VST3-
   Hosting; AAP/`aap-juce` ist experimentell und würde den Aufwand verdoppeln.
2. **Neues touch-first UI** statt Skalierung des Desktop-Layouts.
3. **Projucer Android-Exporter + Gradle**; das Desktop-CMake bleibt unangetastet.
4. **MVP-Umfang:** Sequencer + interner Synth + Presets + Touch-Keyboard +
   MIDI-In/Out + Clock. Export, Recorder, Drag & Drop und VST-Hosting später.
5. **Distribution zuerst als interne APK / Closed Testing**, nicht Play Store.

## 2. Ausgangslage (Fakten aus dem Code-Audit)

| Bereich | Befund |
|---|---|
| Core | `src/core`: 22 Dateien, ~2.279 Zeilen, **JUCE-frei** (nur C++20-Standardbibliothek) — portabel |
| Plugin-Schicht | `src/plugin`: 24 Dateien, ~4.076 Zeilen, JUCE-typisiert |
| UI | Fix 1000×780 (seit Entscheidung 114; zuvor 1000×664), ~135 Controls (54 Slider, 49 Toggles, ~18 Combos, 14 Buttons), kleinste Trefferflächen 26×19 px, Schrift 10–22 pt, kein Touch-Handling |
| Audio | Standalone nutzt JUCE-AudioProcessor; Hosting-VST3 mit 512 Samples vorbereitet; Test-Synth sample-rategetrieben |
| MIDI | Externer `juce::MidiInput` (erstes Gerät) für FA/FC/FB/F8; Keyboard A–K/Y/Z/Leertaste; PPQ 480 |
| Dateien | 120 Presets (JSON) via CWD/App-Pfad, `heptachord.ini` im App-Datenverzeichnis, Debug-Logs mit hartcodiertem Windows-Pfad, Export in `<temp>/Heptachord` |
| Build | CMake 3.28+, C++20, VS18/Ninja-Presets, Catch2 via FetchContent; JUCE 9.0.5 (Submodul `d60b7a78`) |
| Android | **Keine** Gradle-/Manifest-/Toolchain-Dateien im Repo. JUCE-CMake-API: „Android targets are not currently supported"; JUCE 9 selbst unterstützt Android (API 24+, NDK 26, Oboe/AAudio) |
| Tests | 150 Catch2-Fälle; teils mit kompilierte Windows-Pfaden (`HEPTACHORD_SOURCE_DIR`), CI `windows-latest`, pluginval Windows |

## 3. Phasen, Meilensteine, Aufwand

Aufwand als Spanne für **einen Entwickler**. Spalte „mit KI" annimmt durchgehende
KI-Unterstützung beim Schreiben und Review von Code — **nicht** bei Hardwaretests
oder Produktentscheidungen.

| Phase | Ohne KI | Mit KI | Meilenstein / Inhalt |
|---|---:|---:|---|
| 0. Entscheidungen & Setup | 0,5 Wo | 0,3 Wo | Scope festschreiben, Android SDK/NDK, Projucer-Exporter, Gradle-Skelett, JUCE-Flags |
| 1. Core + Tests | 0,5–1 Wo | 0,3–0,6 Wo | `src/core` unverändert übersetzen; Catch2 auf NDK/Linux; pfadabhängige Tests umstellen |
| 2. Audio/MIDI-Grundgerüst | 1–2 Wo | 0,7–1,5 Wo | Oboe/AAudio über JUCE, Sample-Rate/Blockgröße, Touch-Keyboard, USB-MIDI-Berechtigungen, MIDI-Clock-Fallback |
| 3. Mobile-UI | 3–5 Wo | 2–3,5 Wo | Neues Layout: Phone (Portrait) + Tablet (Landscape), Touch-Ziele ≥48 dp, Navigation zwischen Global/Voices/Steps statt 8 Spalten nebeneinander, Preset-/Transport-/Recorder-Zugriff |
| 4. Persistenz | 1 Wo | 0,5–0,8 Wo | 120 Presets in app-private Daten, Ini-Einstellungen, Scoped Storage statt direkter Pfade; Debug-Log-Pfade entfernen |
| 5. Desktop-Specialties abgrenzen | 0,5 Wo | 0,2–0,4 Wo | VST3-Host, `DocumentWindow`, FileChooser/NativeMessageBox, OS-File-Drag, Env-Test-Hooks für Android kompilieren lassen oder deaktivieren |
| 6. QA auf Geräten | 1–2 Wo | 1–2 Wo | Latenz, Touch, Rotation, verschiedene Android-Versionen/Geräteklassen, Battery/Background |
| **MVP gesamt** | **≈ 8–14 Wo** | **≈ 5–10 Wo** | **Lauffähige App mit Sequencer, internem Synth, Presets, Touch-Keyboard, MIDI** |

Danach, separat geschätzt:

| Erweiterung | Ohne KI | Mit KI | Bemerkung |
|---|---:|---:|---|
| MIDI-/WAV-Export & Teilen | 1–2 Wo | 0,5–1 Wo | Android-Share-Intent statt Dateidialog |
| Recorder/ Aufnahme-Workflow | 2–3 Wo | 1–2 Wo | UI + Speicherpfade |
| Feature-Parität Desktop | 4–8 Wo | 3–5 Wo | Zoom, alle Parameter, Batch-Tests |
| AAP-VST-Hosting | 6–12 Wo | 4–8 Wo | Experimentell, breaking APIs, kein Garant |

## 4. Risiken

- **JUCE-Cmake-API unterstützt Android nicht offiziell** — Projucer/Gradle-Pfad
  muss einmal funktionieren; das ist der größte Toolchain-Unbekannte.
- **UI ist der größte Posten** — 54 Drehknöpfe und 49 Toggles passen nicht auf
  ein Handy; hier ist echtes UX-Design nötig, nicht nur Code.
- **Scoped Storage** — alle direkten `File`-Pfade (Presets, Ini, Temp-Exporte)
  müssen auf App-private Verzeichnisse/Content-Provider umgestellt werden.
- **Audio-Latenz auf Android** — Oboe/AAudio sind verfügbar, aber
  geräteabhängig; die 512-Sample-Hosting-Annahme des VST-Adapters gilt nur
  für Desktop und entfällt im MVP.
- **MIDI** — USB-MIDI und Berechtigungen sind Android-spezifisch; der
  „erste MidiInput"-Ansatz ist nicht portabel.
- **Lizenz** — JUCE 9 ist dual (AGPLv3/Kommerziell); für Play Store bzw.
  geschlossene Distribution muss die Lizenz geklärt werden.

## 5. Nicht im MVP

- Externe VST3-Instrumente, Reason-Blockliste, Multi-Bus-Scratchpuffer
- Drag & Drop (OS-Datei-Drag ist Desktop-only)
- Alle Desktop-Auto-Test-Hooks (`HEPTACHORD_AUTO_*`)
- Detaillierte Step-Titelzeile mit 12 Buttons — wird durch mobile Navigation ersetzt

## 6. Quellen

- Lokal: `CMakeLists.txt`, `CMakePresets.json`, `src/core/**`, `src/plugin/**`,
  `tests/test_*.cpp`, `.github/workflows/ci.yml`, `git -C extern/JUCE rev-parse HEAD`
  (`d60b7a78`, JUCE 9.0.5).
- [JUCE Features / OS compatibility](https://juce.com/features/) — JUCE unterstützt Android.
- [JUCE CMake API](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md) — „Android targets are not currently supported".
- [JUCE 9 Minimum Requirements](https://juce.com/whats-new/) — Android 7/API 24+, NDK 26.
- [Android NDK: High-performance audio](https://developer.android.com/ndk/guides/audio) — Oboe/AAudio statt OpenSL ES.
- [AAP-JUCE](https://marketplace.juce.com/products/aap-juce) — experimentelle Android-Plugin-Hosting-Integration.
