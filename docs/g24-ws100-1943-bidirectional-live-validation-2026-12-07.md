# G24 – WS100-1943: Live-Nachweis der bidirektionalen Energieerfassung

**Datum:** 2026-12-07 (Europe/Berlin)
**Pruefling:** WS100-1, Modbus-Slave 1, Gateway-Device `m1`, Treiber `ws100_1943`
**Gateway:** Energy Meter HA-FU, Firmware `EM-HA-FU-1.3.4-ota` (zuletzt beim vorherigen API-Check bestaetigt)
**Testart:** Lesender Vergleich zweier realer REST-Messwertaufnahmen nach physischer Umkehr der Stromrichtung am Messaufbau. Kein Flashen, keine Konfigurationsaenderung.

## Messaufnahmen

| API-Feld | 07.12.2026 ca. 14:18 MEZ | 07.12.2026 ca. 15:28 MEZ | Bewertung |
|---|---:|---:|---|
| `voltage_v` | 232,980 V | 233,950 V | Plausible Netzspannung |
| `current_a` | -0,141 A | -0,132 A | Negatives Vorzeichen bestaetigt |
| `active_power_w` | -11 W | -9 W | Negative Wirkleistung bestaetigt |
| `power_factor` | -0,340 | -0,300 | Negatives Vorzeichen bestaetigt |
| `energy_import_kwh` | 0,640 kWh | 0,640 kWh | Bezug bleibt unveraendert |
| **`energy_export_kwh`** | **0,000 kWh** | **0,010 kWh** | **Einspeisezaehler erhoeht sich um 0,010 kWh** |

Die Messungen wurden im Chat am 07.12.2026 um **13:18:26 UTC** und **14:28:39 UTC** (entspricht 14:18:26 und 15:28:39 MEZ) ueber `GET http://192.168.5.200/api/v1/measurements` abgerufen. Alle angefuehrten Einzelwerte hatten `status: ok`; gemeldete `age_ms` waren jeweils kleiner als ca. zehn Sekunden.

### Beobachtung und Schlussfolgerung

1. Der Benutzer hat die Stromrichtung am Messaufbau physisch umgekehrt. Danach meldete der WS100-1 **negativen Strom und negative Wirkleistung**.
2. Waerend dieses negativen Betriebs stieg der **separate Einspeise-Energiezaehler** von 0,000 auf 0,010 kWh.
3. Der **separate Bezugs-Energiezaehler** blieb dabei bei 0,640 kWh.
4. Damit ist die negative Richtung inklusive des zugeordneten kumulierten Energie-Registers fuer diesen Testaufbau **funktional bestaetigt**. Der positive Bezugszaehlerstand von 0,640 kWh war bereits vorhanden; die fruehere Zunahme im positiven Betrieb ist in diesen beiden Live-Snapshots **nicht gesondert zeitlich nachgewiesen**.
5. Die Home-Assistant-Zuordnung bleibt: `energy_import_kwh` und `energy_export_kwh` als **getrennte** kWh-Entities mit `device_class: energy` und `state_class: total_increasing`; `active_power_w` als vorzeichenbehafteter Momentanwert mit `state_class: measurement`. Kein automatisches Vertauschen der Zaehler aufgrund des Leistungsvorzeichens.

**Status WS100-1943 / WS100-1:** Bidirektionale Grundfunktion, insbesondere **negative Wirkleistung und steigender Einspeisezaehler: PASS (Live-Nachweis)**. Keine vollstaendige metrologische Genauigkeits-/Langzeit- oder Reset-/Powercut-Freigabe.

## Naechster Pruefling: DAC1100 V2

Die DAC1100-V2-Registerbelegung, Vorzeichen und Import-/Export-Energie-Richtung wurden durch den WS100-Test **nicht** validiert. Der DAC bleibt `provisional`; seine Home-Assistant-Kandidaten-Entities sind standardmaessig deaktiviert, und die Kandidaten-kWh-Werte erhalten noch **keine** `total_increasing`-Statistikklasse.

**Naechster Hardware-Schritt:** DAC1100 V2 mit Referenzlast in positiver und negativer Richtung testen. Je Richtung `current_candidate_a`, `active_power_candidate_w`, `energy_import_candidate_kwh`, `energy_export_candidate_kwh`, rohe Modbus-Register, Zeitstempel und Referenzmesswert erfassen. Erst nach bestaetigter Register-/Richtungszuordnung freigeben.

## Nachvollziehbarkeit und Grenzen

- Datenquelle: zwei tatsaechlich ausgefuehrte **nur lesende** API-Abfragen aus dieser Unterhaltung am 07.12.2026.
- Die Differenz von 0,010 kWh ist mit der Register-Aufloesung vereinbar, **aber kein Genauigkeitsnachweis**.
- Die Elektrik des Messaufbaus und die physikalische Energierichtung wurden nicht mit einem unabhaengigen, kalibrierten Referenzzaehler gegengeprueft. Der Test bestaetigt das beobachtete Geraeteverhalten bei der umgekehrten Anschlussrichtung.
- Verwandte Dokumente: [G21 Home Assistant Energiepolitik](g21-ha-bidirectional-energy-policy.md), [G19 Sensor-Einheiten](g19-ha-sensors-units-statistics.md).
