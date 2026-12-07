# G25 – DAC1100 V2: Positive Bezugsrichtung an Slave 4 beobachtet

**Prüfdatum:** 07.12.2026, 16:30 MEZ.
**Gerät:** DAC-4, Modbus-Slave 4, Slot `m4`, DAC1100 V2.
**Firmware auf dem Gateway:** `EM-HA-FU-1.3.4-ota`.

## Live-Messungen per REST (nur lesend)

| Messwert | 16:30:29 MEZ | 16:30:40 MEZ |
|---|---:|---:|
| `voltage_candidate_v` | 235,367 V | 235,306 V |
| `current_candidate_a` | +0,106 A | +0,105 A |
| `active_power_candidate_w` | +8,535 W | +8,646 W |
| `power_factor_candidate` | +0,403 | +0,411 |
| `energy_import_candidate_kwh` | 0,001 kWh | 0,001 kWh |
| `energy_export_candidate_kwh` | 0,000 kWh | 0,000 kWh |

Am selben Tag, **14:18:26 MEZ**, lieferte DAC-4 noch `energy_import_candidate_kwh = 0,000` und `energy_export_candidate_kwh = 0,000`. Der positive Bezugszaehler stieg somit **zwischen diesen REST-Aufnahmen von 0,000 auf 0,001 kWh**. Alle Werte hatten bei den aktuellen Abfragen den Status `ok`.

**Ergebnis:** Die **positive Wirkleistungs-/Stromrichtung** und eine **Zunahme des Bezugsenergiezaehlers** sind fuer DAC-4 funktional beobachtet. Das ist ein belastbarer Zwischenstand fuer den lokalen Testaufbau, aber keine Kalibrierung, keine Genauigkeitsfreigabe und noch **keine komplette DAC1100-V2-Registerprofil-Freigabe**.

## Stand der negativen Richtung

- **DAC-3 (Slave 3):** Der Benutzer plant als naechsten Schritt eine negative Last / Einspeise-Testanordnung. Bei den aktuellen REST-Aufnahmen lag `current_candidate_a` bei +0,044 bis +0,045 A und `active_power_candidate_w` bei 0 W; beide Kandidaten-Energiezaehler standen auf 0,000 kWh.
- Die negative Wirkleistungsrichtung und das korrekte `energy_export_candidate_kwh`-Register wurden am DAC somit **noch nicht nachgewiesen**.
- Die DAC-Felder bleiben im REST-Antwortschema `verification: "provisional"`, in Home Assistant standardmaessig deaktiviert und nicht als Energie-Dashboard-Zaehlwerte mit `total_increasing` freigegeben.

## Firmware-Status / naechster Schritt

Zur sauberen Versionierung wird diese gemessene Richtung als **maschinenlesbares Firmware-Pruefprotokoll** unter `firmware/validation/dac1100-v2-direction-validation.json` abgelegt. Das Protokoll ist absichtlich nicht auf einzelne Firmware-Slots als dauerhafte Firmware-Freigabe festverdrahtet: Bei wechselnder Slave-Konfiguration koennen Slot 3 und 4 auf andere physische Geraete zeigen.

**Wichtig:** Es wird **kein Firmware-Binaerimage geändert oder geflasht**, weil der negative DAC-Test noch aussteht und der automatische Recovery-/Rollback-Pfad nicht freigegeben ist. Nur der verifizierte Prüfstand wird in Git dokumentiert. Sobald DAC-3 mit negativer Last getestet ist, koennen Registermapping, Vorzeichenregeln und gemeinsame Treiberfreigabe zusammen angepasst, getestet und danach gezielt als neue Firmwareversion gebaut werden.
