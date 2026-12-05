# G14 – Home Assistant Sensor-Metadaten und SI-Einheiten

**Datum:** 2026-12-05

Die Firmware stellt über `GET /api/v1/measurements` den Wert und Status jedes Modbus-Feldes bereit. Bereits die Feldnamen im API-Schema enthalten die Basiseinheit (`_v`, `_a`, `_w`, `_va`, `_var`, `_hz`, `_kwh`). Es existiert **noch kein separater Metadaten-Endpunkt** auf dem RP2040.

**Verbindliches v1-Mapping für die kommende Home-Assistant-Integration:** `home-assistant/measurement_schema.json`. Es ist maschinenlesbar, legt `unit`, `device_class`, `state_class`, `suggested_precision`, `verification` und `energy_dashboard_enabled` für alle 18 dokumentierten Messwertfelder fest und wird durch `home-assistant/tests/test_measurement_schema.py` geprüft.

| Messwert | API-Feld (WS100) | Einheit | HA device_class | HA state_class |
| --- | --- | --- | --- | --- |
| Spannung | `voltage_v` | V | voltage | measurement |
| Strom | `current_a` | A | current | measurement |
| Wirkleistung | `active_power_w` | W | power | measurement |
| Scheinleistung | `apparent_power_va` | VA | apparent_power | measurement |
| Blindleistung | `reactive_power_var` | var | reactive_power | measurement |
| Frequenz | `frequency_hz` | Hz | frequency | measurement |
| Leistungsfaktor | `power_factor` | keine | power_factor | measurement |
| Energiebezug, kumuliert | `energy_import_kwh` | kWh | energy | total_increasing |
| Energieeinspeisung, kumuliert | `energy_export_kwh` | kWh | energy | total_increasing |

Das `total_increasing`-Mapping setzt voraus, dass die beiden Gesamtzählerstandsregister tatsächlich kumulative, sinnvoll zurücksetzende und nicht fallende Größen sind. Bei einem tatsächlich saldierenden oder abwärtszählenden Register ist `total_increasing` falsch; dann müssen Messwerte und HA-Darstellung angepasst werden.

**DAC1100 V2:** Der derzeitige API-Typ liefert Felder mit `_candidate_` und `verification: "provisional"`, weil genaue Leistungs-/Energieregister und die Richtung noch nicht hardwareseitig validiert wurden. Im Schema sind Einheiten formal erfasst, aber die automatischen Energie-Dashboard-Zähler bleiben für DAC bis zu dieser Freigabe deaktiviert. Keinesfalls provisorische negative Richtung durch Erraten in eine Energieeinspeisung umdeuten.

**Kommunikationsstatus:** `status: "stale"` oder `"unknown"` ergibt in Home Assistant `native_value=None` beziehungsweise nicht verfügbar; niemals als künstliche 0 W oder 0 kWh speichern. Ist ein tatsächlich gültiger Wert 0, bleibt das ein Zahlenwert 0.

**Einheitenkonzept:** RP2040 sendet weiterhin seine originalen Werte in den definierten Einheiten. Home Assistant erzeugt die Sensoren anhand zentraler Metadaten mit `native_unit_of_measurement`, `device_class`, `state_class` und `unique_id` je Gateway-UID/Slave/Feld. Benutzerseitige Anzeigeumrechnung W ↔ kW ist getrennt von der nativen Messwertauflösung. Festgelegte `suggested_precision` ist nur eine Anzeigeempfehlung und verändert keine Daten.

**Rollout:** Die aktuelle Firmware wurde nicht verändert, neu kompiliert oder geflasht. Die nächste HA-Integration soll das JSON-Mapping als Source of Truth benutzen; danach können wir bei Bedarf einen `GET /api/v1/metadata`-Endpunkt einführen, ohne bereits erzeugte Entity-IDs oder physikalische Einheiten zu verändern. Auch die noch fehlende mDNS/Zeroconf-Discovery bleibt ein separater Entwicklungsschritt.

**Prüfung:** `python home-assistant/tests/test_measurement_schema.py` – 4/4 Tests PASS.
