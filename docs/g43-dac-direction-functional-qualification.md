# G43 – DAC1100 V2: funktionale Richtungsfreigabe verbindlich hinterlegt

Stand: 2026-12-09. Dies ist eine **Korrektur der Statusabbildung aus vorhandenen Prüfprotokollen**, keine neue Hardwaremessung.

## Eindeutige Statusentscheidung

- **directional_function_qualification = fully_qualified**: Innerhalb des klar abgegrenzten Prüfumfangs **positive Energiebezugsrichtung, negative Einspeiserichtung und zugehöriges Wirkleistungsvorzeichen** sind die dokumentierten Funktionstests vollständig bestanden.
- **directional_function_verification = functional_verified**: Die drei Felder `active_power_candidate_w`, `energy_import_candidate_kwh`, `energy_export_candidate_kwh` werden schema- und protokollseitig als funktional geprüft markiert.
- **metrological_qualification = not_evaluated**: Daraus folgt keine Aussage über eichfähige Genauigkeit, Kalibrierung, Langzeit-Resetverhalten oder nicht geprüfte DAC-Felder. Diese Bereiche werden ausdrücklich **nicht fälschlich als vollständig geprüft** deklariert.

## Nachweise, die nicht erneut als offen bezeichnet werden dürfen

Die Referenzen [G25](g25-dac1100-v2-positive-import-live-validation-2026-12-07.md), [G26](g26-dac1100-v2-bidirectional-firmware-build-2026-12-07.md), [G27](g27-dac1100-v2-i18n-current-semantics-v136.md) und `firmware/validation/dac1100-v2-direction-validation.json` enthalten die reale Hardwareprüfung vom 07.12.2026:

- DAC-4 Import: +8,535 bis +8,646 W, Bezug kumulativ 0,000 → 0,001 kWh, Export blieb 0.
- DAC-3 Export: −9,491 bis −9,614 W, Einspeisung kumulativ 0,000 → 0,001 kWh, Import blieb 0.
- Stromvorzeichen nicht als signed bestätigt; Stromangabe ist ein Betrag.

Die neue schemaübergreifende Metadatenkennung `functional_verification` dokumentiert diese abgeschlossene Prüfung auch bei den `candidate`-Feldern, **ohne deren Identität oder bereits aktive Home-Assistant-Entitäten zu verändern**.

## Abgrenzung von REST-Verifikationsfeld

Die Firmware der aktuell installierten Version 1.3.12 liefert für die drei Felder weiterhin `verification: direction_verified`. Das bedeutet exakt die bereits bestandene funktionale Richtungsprüfung. Ein Wechsel dieses öffentlichen REST-Vertragstextes auf `functional_verified` würde einen separaten Firmware-Release und API-Vertragstest erfordern; er ist für diese Korrektur **nicht notwendig**. Das allgemeine Feld `verification: provisional` im Home-Assistant-Schema betrifft die verbleibende Messprofil-/Kalibrierungsfreigabe und hebt die feldbezogene Richtungsfreigabe nicht auf.

G42: Home Assistant bietet für die sechs aktivierten kumulierten Energiezähler bereits `state_class: total_increasing`; das wurde live geprüft.

## Regression

`home-assistant/tests/test_measurement_schema.py` sichert den neuen funktionalen Status, die drei betroffenen Felder und die separate Nichtbehauptung einer metrologischen Vollqualifizierung ab.
