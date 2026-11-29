# Pentatonik als zwei Stufentabellen mit eigenem Grad-Raum

Status: accepted (2026-11-28, Grill-Runden 1–4, siehe
`docs/plan-pentatonik-noten-piano-roll.md`)

Heptachord kennt ausschliesslich diatonische Skalen (acht Stufentabellen mit
sieben Eintraegen pro Oktave). Der Nutzer will die Dur- und die
Moll-Pentatonik ueber dieselbe Combobox waehlbar machen wie die Modi
(phrygisch, lydisch, …) und Aufnahmen/Exports in diesem Modell haben.
Pentatonik ist dabei keine neue Tonleiter, sondern eine **Gradmenge** innerhalb
der Dur- bzw. Moll-Tabelle (Weggang der 4. und 7. bzw. 2. und 6. Stufe).

## Entscheidung

1. **Zwei neue Skalen-Choices, angehaengt:** `kNumScales` 8 -> 10; Position 8 =
   „Pentatonik Dur" (Halbton-Offsets `{0, 2, 4, 7, 9}`), Position 9 =
   „Pentatonik Moll" (`{0, 3, 5, 7, 10}`). Indices 0–7 bleiben unveraendert,
   bestehende Presets und die 96 Factory-Presets guelten ohne Migration.
2. **Oktave = 5 Stufen bei Pentatonik:** `degreeToSemitone` nutzt die
   Tabellengroesse als Gradbasis (`floorDiv(grad, n)` mit n = 7 diatonisch,
   n = 5 pentatonisch; Semiton = Tabelle[r] + 12 · q). Gradabstaende
   (`h_i.degree` ±14, `sN.offset` ±7) bleiben unveraendert als *Stufenzählung*
   gueltig; ihre Intervalle verschieben sich bei Pentatonik-Auswahl (ein
   diatonischer „Terz-Schritt" +2 ist pentatonisch +3). Kein Nachfilter, keine
   feste Halbtonzahl — die Stimmen bleiben **per Konstruktion** in der Skala
   (Kernprinzip ADR 0004/Spec 3.5).
3. **Semantik der Aufnahme:** Die generierte Harmonie (Thru + H1–H3) erzeugt
   bei gewaehlter Pentatonik ausschliesslich Töne der gewaehlten Tabelle;
   REC, MIDI-Export und NOTEN-Export spiegeln das ohne eigenen Filter
   (die Planung laeuft bereits ueber die Stufentabelle).
4. **Labels konstant:** „Pentatonik Dur"/„Pentatonik Moll" bleiben in allen drei
   Bezeichnungsmodi (Deutsch / International b / #) unveraendert — es kommt
   kein Notenname vor, der umgeschaltet gehoerte.
5. **Preset-Schema:** `schemaVersion` bleibt 1; keine Lademigration, da alte
   Indizes unveraendert bleiben. Nur die Choice-Range des Parameters `scale`
   wird 0–9 (Parameter-Tabelle + Golden-File `tests/parameter_ids.txt`
   neu erzeugen).
6. **Factory-Presets:** +24 (12 Grundtoene × 2 Pentatonik-Skalen), gesamt 120.
7. **Keine neuen Parameter** fuer die Anzeigen der Features 2/3 — sie sind
   rein darstellend und immer sichtbar (kein Toggle, keine frozen ID,
   Entscheidung 40 bleibt unberuehrt).

## Consequences

- Bestehende Presets bleiben byte-kompatibel; **neue** Presets mit Skalen-Index
  8/9 werden von aelteren Heptachord-Versionen nicht korrekt dargestellt
  (forward-only, akzeptiert).
- `kDegreesPerOctave` als globale Konstante haelt nicht mehr: die Gradbasis
  wird zum *Skalenattribut* (Implementation in `Scales.*` muss die Tabellen-
  groesse tragen; `ScaleTable` ist derzeit `std::array<int, 7>`).
- `snapToScale` (Rastung) arbeitet bereits ueber `scaleTable` und profitiert
  automatisch — Rastung auf Pentatonik verlangt keine Extralogik.
- Die neuen Stufentabellen erfordern Anpassungen in Spec 3.1/3.5,
  `parameters.toml` (choice-Range), Bezeichnungs-Tabellen und CHANGELOG;
  T21–T23 des Plans werden zu Testfaellen.
- Features 2 (Notenanzeige) und 3 (Piano-Roll) haengen nur an der
  Plugin-Schicht; der Core liefert lediglich eine JUCE-freie Token-Funktion
  (ADR 0007 bleibt gewahrt).
