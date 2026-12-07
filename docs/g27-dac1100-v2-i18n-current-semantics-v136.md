# G27 – DAC1100 V2: Korrektur der I18N-Texte und Stromsemantik

**Datum:** 07.12.2026
**Firmware-Quellstand:** `EM-HA-FU-1.3.6-ota`
**Status:** OTA-Labor-Build erfolgreich, kein Flash und keine produktive OTA-Freigabe.

## Warum diese Korrektur notwendig war

In V1.3.5 waren zwar bereits drei DAC-Felder im REST-Vertrag als `verification: "direction_verified"` gekennzeichnet und die Kartenüberschrift angepasst. Die eingebettete Weboberfläche enthielt in `const labelMap` aber weiterhin sieben alte Feldbeschriftungen mit `ungeprüft` / `unverified`, darunter die bereits bestätigte Wirkleistung und Import-/Export-Energie. Das war inhaltlich irreführend.

## Feldbezogene Korrekturen

| API-Feld (unverändert) | Neue deutsche UI-Anzeige | Inhaltliche Aussage |
|---|---|---|
| `current_candidate_a` | Strombetrag (ohne Richtung) | Positive Betragsanzeige, selbst bei negativer Wirkleistung; noch kein signierter Strom |
| `active_power_candidate_w` | Wirkleistung (Richtung geprüft) | Vorzeichen positiv/negativ live bestätigt |
| `energy_import_candidate_kwh` | Energiebezug (Richtung geprüft) | Steigender Bezugszähler an DAC-4 bestätigt |
| `energy_export_candidate_kwh` | Energieeinspeisung (Richtung geprüft) | Steigender Einspeisezähler an DAC-3 bestätigt |
| `reactive_power_candidate_var` | Blindleistung (vorläufig) | Keine vollständige physikalische Freigabe |
| `apparent_power_candidate_va` | Scheinleistung (vorläufig) | Keine vollständige physikalische Freigabe |
| `power_factor_candidate` | Leistungsfaktor (vorläufig) | Negatives Vorzeichen beobachtet, aber keine Genauigkeitsfreigabe |

Spannung und Netzfrequenz bleiben ebenfalls vorläufig beschriftet. Die englischen Gegenstücke wurden entsprechend aktualisiert. Der alte I18N-Hinweis zur noch zu prüfenden Registerzuordnung ist durch eine präzisere Formulierung ersetzt.

**Entscheidung zum Stromvorzeichen:** Keine künstliche Negation aufgrund von negativem Leistungsfaktor oder negativer Wirkleistung. Ein Vorzeichenwechsel wäre eine abgeleitete, nicht gemessene Größe. Die Messgröße bleibt ein **Strombetrag**. Eine optionale zusätzliche abgeleitete richtungsbehaftete Stromgröße könnte später klar getrennt und beschriftet ergänzt werden.

## API-Verträglichkeit und Hardware

Alle Modbus-Registeradressen und bestehenden JSON-Feldnamen sind unverändert. `direction_verified` bleibt auf Wirkleistung und die beiden Energierichtungszähler begrenzt. Strom und weitere DAC-Messwerte behalten `verification: "provisional"`, sodass HA-Statistiken nicht irrtümlich freigeschaltet werden.

**Wichtig:** Das derzeitige physische Gateway meldete bei der Prüfung noch `EM-HA-FU-1.3.4-ota`. Daher sieht der Nutzer auf dem Gerät weiterhin die alten UI-Texte, bis ein sorgfältig abgesichertes Update auf die neue Firmware durchgeführt wird. Ein solcher Flash ist in diesem Arbeitsschritt **nicht** erfolgt.

## Prüfergebnisse

- Firmware-Regressionstest: **6/6 PASS**, einschließlich I18N-Textprüfung.
- Home-Assistant-Offline-Test: **58/58 PASS**.
- GitHub-Release-Tests: **12/12 PASS**.
- PlatformIO `ota_lab`: **BUILD SUCCESS**, Flash-Layout-Guard **PASS**.
- Binärdatei: `firmware/.pio/build/ota_lab/firmware.bin` (181568 Bytes), SHA256 `E7ECFEE67743BEB24D09373F9100290F35DA4F71B5F881DF5242B7B65A759269`.
- UF2: `firmware/.pio/build/ota_lab/firmware.uf2`, SHA256 `710A1286E812FB752736F7DB3BCAF5CFFA16543F2F4D0A53DC8AD0FD0AD189E4`.

Keine Home-Assistant-Installation, keine Firmware-Übertragung und keine Änderung der Zählerkonfiguration.
