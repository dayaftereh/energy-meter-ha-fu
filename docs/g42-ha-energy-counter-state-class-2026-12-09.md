# G42 – Home Assistant Zählerstände mit state_class (2026-12-09)

## Problem

Die bestehenden DAC1100-V2-Energiezählerstände in Home Assistant zeigten `device_class: energy` und `unit_of_measurement: kWh`, aber **kein `state_class`**. Dadurch konnte Home Assistant keine normalen Energie-Langzeitstatistiken dafür aufbauen.

## Ursache

Das versionierte Schema in `custom_components/energy_meter_ha_fu/measurement_schema.json` definiert für Import und Export bereits `state_class: total_increasing`. Die Plattform `sensor.py` überschieb für Felder mit `verification: provisional` und `device_class: energy` den Klassenwert aber mit `None`. Alle drei DAC1100-V2-Geräte nutzen die entsprechenden Kandidatenfelder.

## Änderung

- Integration **0.3.0 → 0.3.1**.
- `SensorEntityDescription.state_class` kommt nun direkt aus dem Schema; auch für die ausdrücklich aktivierten DAC1100-V2-Energiezählerstand-Sensoren: `total_increasing`.
- **Die bestehenden `unique_id` und `entity_id` wurden nicht geändert.**
- Die `entity_registry_enabled_default`-Sperre für vorläufig validierte Felder bleibt bestehen; Benutzeraktivierungen bleiben erhalten.
- Negative kumulierte Werte werden weiterhin in `native_value` abgefangen. Keine Änderung des Firmware-Registers, des Modbus-Zyklus oder der OTA-Funktion.
- Alle 66 Home-Assistant-Regressionsprüfungen erfolgreich; `ha core check` bestanden; Deployment und HA-Neustart erfolgreich.

## Authentifizierte Live-Prüfung

`G42_TOTAL_INCREASING_PASS=6`: sechs von sechs Energiezählerständen liefern über `/api/states`:

| Gerät | Bezug kWh | Einspeisung kWh |
|---|---:|---:|
| M01 HWR | 0.258 | 0.210 |
| M02 Trockner | 1.169 | 0.000 |
| M03 Waschmaschine | 0.001 | 0.000 |

Alle sechs melden `state_class=total_increasing`, `device_class=energy` und `unit_of_measurement=kWh`. Registry: 30 HA-FU-Entitäten, null deaktiviert. Home Assistant HTTP 200.

## Bekannte Einschränkung

Diese Freigabe betrifft die **Home-Assistant-Statistikdeklaration**, nicht die metrologische vollständige Validierung des DAC1100-V2-Registerprofils. Der `verification: provisional`-Status bleibt korrekt und wird nicht auf `validated_profile` geändert. Insbesondere sollten Vorzeichen, Zählerrücksetzungen und Import-/Export-Richtung weiterhin bei realem Lastwechsel beobachtet werden. `total_increasing` kann bei fehlerhaft fallenden Zählerwerten falsche Summen bzw. vermeintliche Zählerresets in HA erzeugen. Das erste Statistikintervall wird zeitversetzt geschrieben.

Werte wie Spannung, Strom, Frequenz und Wirkleistung behalten `measurement` als `state_class`. Weitere Firmware- oder Geräteänderungen waren nicht nötig.
