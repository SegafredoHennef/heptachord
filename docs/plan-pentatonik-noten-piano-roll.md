# Plan — Heptachord: Pentatonik-Aufnahme, alphanumerische Notenanzeige, Piano-Tasten-Anzeige

**Status:** Beschlusssicher — Grill-Runden 1–4 abgeschlossen (2026-11-28);
Entscheidungen festgehalten in **ADR 0011** (`docs/adr/0011-pentatonik-als-stufentabellen.md`)
und Entscheidungs-Log Runde 25 (Entscheidungen 104–112). `GLOSSARY.md` aktualisiert.
**Erstellt:** 2026-11-28
**Bezug:** v0.1.7 (lokaler `main` = `6f81f99`; kein Tag `v0.1.7`; Branch `feature/v0.1.7-highlight-direction-instrument`)
**Quelle:** Nutzer-Wunsch (2026-11-28) — Aufnahme von Pentatonik in Dur und Modell zur Auswahl bei den Modi; Anzeige der Noten der Steps als alphanumerische Zeichen; Anzeige der zu drückenden Piano-Tasten (ggf. Piano-Roll in letzter Zeile).

---

## 1. Ziel

Drei ergänzende Fähigkeiten am Step-Weaver „Heptachord", die über die bestehende
v0.1.7-Funktionsmenge hinausgehen:

1. **Pentatonik-Aufnahme:** Aufnahmen (bzw. generierte Linien) im Pentatonik-Modell
   in Dur und weiterem Modell je Modi/Skala.
2. **Notenanzeige:** Anzeige der Noten der jeweiligen Steps als **alphanumerische
   Zeichen** (ASCII, z. B. `C4`, `Eb4`, `A2`).
3. **Piano-Tasten-Anzeige:** Anzeige der jeweils zu drückenden Piano-Tasten —
   optional als Piano-Roll in der letzten Zeile der Step-Ansicht.

## 2. Ausgangslage (Ist-Zustand)

| Aspekt | Ist | Quelle |
|---|---|---|
| Skalenmodell | Diatonisch (Gradbasis, 8 Skalen, ADR-0004/003) | `docs/03-spezifikation.md` §3, `src/core/Scales.*` |
| Stimmenpitch | `pitch_i = baseGrad + h_i.degree + sN.offset` (diatonisch) | `docs/03-spezifikation.md` §3.5, `src/core/StepPlanner.*` |
| Pentatonik | **Nicht** vorhanden — Pentatonik ist eine Gradmenge, keine diatonische Skala | — |
| Aufnahme | REC/SPEICHERN/PLAY/DRAG (ADR 0010, M2/M5), MIDI-Export (PPQ 480, 4 Spuren, ADR 0086) | `src/core/MidiRender.*`, `src/plugin/MidiExport.*`, `src/plugin/ProcessorBridge.*` |
| NOTEN-Export | MIDI + Text/CSV, Schritt 1-basiert, Off gehört zum On | `src/plugin/MidiExport.*`, `tests/test_midirender.cpp` |
| Notenanzeige im Editor | **Fehlt** — Step-Grid zeigt Aktiv-Toggle/Masken, keine Noten als Text | `src/plugin/PluginEditor.*` |
| Piano-Tasten-Anzeige | **Fehlt** — nur ComputerKeyboard (A–K = C–C, Y/Z runter, X rauf, Leertaste = Transport, T19) | `src/plugin/ComputerKeyboard.*` |
| ComputerKeyboard | Standalone Mini-Klaviatur, QWERTZ-freundlich | ADR 0073/T19 |

## 3. Feature 1 — Aufnahme von Pentatonik in Dur und Modell zur Auswahl bei den Modi

### 3.1 Ziel
Pentatonische Bass-/Melodie-Linien (Dur-Pentatonik zuerst) im Step-Weaver
aufnahmen bzw. als Aufnahme-/Export-Zyklus verwenden; Modell (Pentatonik-Variante)
pro Modi/Skala auswählbar.

### 3.2 Ist-Analyse
- Die Harmonie wird aus **Graden** einer diatonischen Skala gebildet
  (Grad → Halbton via `degreeToSemitone`, Floor-Div).
- Pentatonik = **Gradmenge** innerhalb der Dur-/Moll-Tabelle: Dur-Pentatonik
  lässt die 4. und 7. Stufe weg (Offsets {0, 2, 4, 7, 9}), Moll-Pentatonik
  lässt die 2. und 6. Stufe weg ({0, 3, 5, 7, 10}).
- Damit ist Pentatonik **keine neue Skala** im bisherigen Sinne, sondern eine
  abgeleitete Gradmenge → sauberer Einstieg über die Grad-Ebene.

### 3.3 Gestaltung (entschlossen — ADR 0011, Runde 25)

Aus den Optionen A/B/C wurde die **Variante A als Gradmenge** beschlossen:

- **Zwei neue Choices, angehängt:** Index 8 „Pentatonik Dur", Index 9
  „Pentatonik Moll"; `kNumScales` 8 → 10. Indices 0–7 unverändert → 96
  Factory-Presets und alle bestehenden Presets bleiben gültig ohne Migration;
  `schemaVersion` bleibt 1. Folgt nur choice-Range 0–9 in `parameters.toml`
  + Golden-File `tests/parameter_ids.txt`.
- **Labels konstant** in allen drei Bezeichnungsmodi (Deutsch / International b/#).
- **Grad-Raum: Oktave = 5 Stufen** bei Pentatonik — `degreeToSemitone` nutzt
  die Tabellengröße als Gradbasis (`floorDiv(grad, n)`, n = 7 diatonisch,
  5 pentatonisch). Gradabstände bleiben als Stufenzählung gültig; Intervalle
  verschieben sich (diatonisch +2 = Terz, pentatonisch +3). Kein Nachfilter.
- **Semantik:** Die generierte Harmonie (Thru + H1–H3) erzeugt bei gewählter
  Pentatonik ausschließlich Töne dieser Tabelle; REC, MIDI- und
  NOTEN-Export spiegeln das ohne eigenen Filter.
- **+24 Factory-Presets** (12 Grundtöne × 2), gesamt 120.
- **Kein neuer Parameter** für die Anzeigen der Features 2/3 (Entscheidung 40
  bleibt unberührt).

## 3.5 Akzeptanzkriterien

- T21: Pentatonik-Dur erzeugt Stimmen nur auf {0,2,4,7,9}.
- T22: Pentatonik-Moll erzeugt Stimmen nur auf {0,3,5,7,10}.

### 3.5.1 Verifikation (2026-11-28)

- **T21 (Pentatonik-Dur):** Korrekt. Dur-Tabelle (`src/core/Scales.cpp`,
  `kTables[0]`) = {0,2,4,5,7,9,11}. Die Pentatonik entfernt den Grad mit der
  Halbtonwert 5 (die Quarte als Terz-Position) → Grad-/Halbton-Menge
  {0,2,4,7,9}. Stimmen (Thru + H1–H3) bleiben damit ausschließlich innerhalb
  dieser Menge.
- **T22 (Pentatonik-Moll):** Korrekt. Moll-Tabelle (`kTables[1]`) = {0,2,3,5,7,8,10}.
  Die Pentatonik entfernt den Halbtonwert 2 (b2) → Grad-/Halbton-Menge
  {0,3,5,7,10}.

**Bewusst so formuliert:** Die Kriterien beziehen sich auf die Pentatonik-Auswahl
(im Sinne einer Gradmenge innerhalb der diatonischen Skala); die volle
Diatonik (z. B. Dur mit 7 Tönen) erzeugt bewusst auch Töne außerhalb der Pentatonik.
Pentatonik ist seit Core-M4 + Presets (Entscheidungen 104–113) **implementiert**
und im Editor auswählbar (Indices 8/9); T21/T22 sind erfüllt.
- T23: Modell-Auswahl wirkt wie Scale-Auswahl (Retune am nächsten Step-Rand).

## 4. Feature 2 — Alphanumerische Notenanzeige je Step (entschlossen)

### 4.1 Ziel
Für die aktiven Schritte die klingenden Noten als **alphanumerisches Zeichen**
(z. B. `C4`, `Cis4`, `Eb4`) anzeigen.

### 4.2 Gestaltung (Entscheidung 108/112)
- **Format:** Pitch-Token mit Oktavnummer, MIDI-Standard **60 = C4**
  (scientific pitch notation), z. B. `C4`, `Cis4`, `Bb3`, `F#2`.
- **Umfang:** alle vier Stimmen (Thru, H1, H2, H3) je Step, feste
  Reihenfolge; ruhende Stimmen (Rest/maske aus) zeigen `–`.
- Core-Hilfsfunktion (JUCE-frei, ADR 0007):
  `notenames::noteToken(int pitch, int nameMode)` → ASCII-Token.
- Das Token folgt dem eingestellten Bezeichnungsmodus
  (Deutsch / International b/#; Entscheidung 83).
- Anzeige im Editor: Zeile pro Step-Spalte; laufender Step hervorgehoben.

### 4.3 Akzeptenzkriterien
- T24: Token ist rein alphanumerisch (kein Unicode/Sonderzeichen).
- T25: Token entspricht der angezeigten Noten (Pitch → Token → Pitch roundtrip).

## 5. Feature 3 — Piano-Tasten-Anzeige / Piano-Roll (entschlossen)

### 5.1 Ziel
Anzeige, welche Piano-Tasten für die klingenden Stimmen des jeweiligen Steps zu
drücken sind — als Piano-Roll in der letzten Zeile unterhalb des Step-Grids.

### 5.2 Gestaltung (Entscheidung 109)
- **Feste Zeile unter dem Step-Grid:** eine aufsteigende Tastatur von links
  nach rechts (Töne, keine Zeitachse — die Spalten oben bleiben die Zeitachse).
- **Reichweite:** vom tiefsten zum höchsten Ton des aktuellen Zyklus (aus den
  klingenden Stimmen aller aktiven Steps abgeleitet, mindestens eine Oktave,
  auf einen sinnvollen Bereich geklemmt).
- **Hervorhebung:** der laufende Step hebt die zu drückenden Tasten der vier
  Stimmen hervor; Ruhestimmen bleiben dunkel.
- Mapping: MIDI-Pitch → Tastenposition; Beschriftung mit demselben
  Pitch-Token wie Feature 2 (Bezeichnungsmodus).
- Anzeige für den aktuellen Step aller maskierten + angeschlagenen Stimmen
  (z. B. „C4 / E4 / G4" → Tasten C4, E4, G4).

### 5.3 Akzeptanzkriterien
- T26: Für Step mit 2 angeschlagenen Stimmen zeigt die Anzeige die korrekten Tasten.
- T27: Piano-Roll-Zeile deckt die angezeigten Tasten ab (von links nach rechts).

## 6. Risiken / Abhängigkeiten
- Frozen Parameter-IDs (Entscheidung 40) + Preset-SchemaVersion (Entscheidung 46) →
  jede neue Parameter-Ergänzung erfordert ADR, Migration, Entscheidungs-Log-Eintrag,
  CHANGELOG, Golden Tests.
- Core-Änderung (Pentatonik) muss vor Plugin/UI kommen; Tests via Catch2 + Golden Files.
- UI-Anzeige (Features 2/3) hängt von Core-Token-Funktion ab.

## 7. Nächste Schritte
1. ~~Entscheidung/ADR~~ ✅ erledigt: **ADR 0011**, Entscheidungs-Log Runde 25
   (104–112), GLOSSARY.md aktualisiert.
2. ~~**Core-M4:** Pentatonik-Tabellen (5-er-Grad-Raum, `degreeToSemitone` mit
   Tabellengröße), `parameters.toml` choice-Range 0–9, Golden-File
   `tests/parameter_ids.txt` neu, `noteToken()`; Tests T21–T25.~~ ✅ erledigt
   (157 Testfälle / 22.052 Assertions grün; Golden-File unverändert, IDs frozen).
3. ~~**Presets:** +24 Factory-Presets (12 × 2), gesamt 120.~~ ✅ erledigt
   (p-Reihe p01–p24, Entscheidung 113).
4. ~~**M3/UI:** Notenanzeige im Step-Grid + Piano-Roll-Zeile (T26/T27).~~ ✅ erledigt
   (Entscheidung 114; Fensterhöhe 664→780; 160 Testfälle / 22172 Assertions).
5. **Doku:** Spec §3.1/§3.5 ergänzen, CHANGELOG, Release-Integration (v0.1.8).
