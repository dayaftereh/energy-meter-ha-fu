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

Diese Freigabe betrifft die **Home-Assistant-Statistikdeklaration**, nicht die metrologische vollständige Validierung des DAC1100-V2-Registerprofils. Der `verification: provisional`-Status bleibt korrekt und wird nicht auf `validated_profile` geändert. **Die positive Bezugsrichtung und die negative Einspeiserichtung wurden bereits am 07.12.2026 auf echter Hardware erfolgreich nachgewiesen (G25/G26).** Offen bleiben die vollständige Genauigkeitskalibrierung mit Referenzzähler, das Langzeit-/Resetverhalten und die physikalische Freigabe weiterer Felder. Das DAC-Stromfeld ist als Betrag ohne bestätigtes Vorzeichen zu interpretieren. `total_increasing` kann bei fehlerhaft fallenden Zählerwerten falsche Summen bzw. vermeintliche Zählerresets in HA erzeugen. Das erste Statistikintervall wird zeitversetzt geschrieben.

Werte wie Spannung, Strom, Frequenz und Wirkleistung behalten `measurement` als `state_class`. Weitere Firmware- oder Geräteänderungen waren nicht nötig.

## Bereits bestandene Richtungsabnahme (nicht erneut als offen markieren)

Quelle: [G25](g25-dac1100-v2-positive-import-live-validation-2026-12-07.md), [G26](g26-dac1100-v2-bidirectional-firmware-build-2026-12-07.md), [G27](g27-dac1100-v2-i18n-current-semantics-v136.md) sowie `firmware/validation/dac1100-v2-direction-validation.json`.

- **DAC-4 (Slave 4), Bezug:** +8,535 bis +8,646 W; Bezugszähler von 0,000 auf 0,001 kWh gestiegen; Einspeisung blieb 0,000 kWh.
- **DAC-3 (Slave 3), Einspeisung:** −9,491 bis −9,614 W; Einspeisezähler von 0,000 auf 0,001 kWh gestiegen; Bezug blieb 0,000 kWh.
- **Wirkleistung und beide Energierichtungszähler:** `direction_verified`; `overall_profile_status: direction_functionally_verified`.
- **Strom bei Einspeisung:** +0,132 bis +0,133 A; bewusst als Strom**betrag** und nicht als vorzeichenbehafteter Strom klassifiziert.

**Wichtig zur Terminologie:** Das allgemeine REST/HA-Schema enthält noch `verification: provisional` für DAC-Kandidatenfelder. Diese pauschale Kennzeichnung darf nicht als Aussage interpretiert werden, dass die oben genannten **Richtungs-Funktionstests nicht stattgefunden** hätten. Sie bedeutet allein, dass keine vollständige metrologische Profil- und Langzeitfreigabe erteilt wurde. Kein erneuter Richtungs-Funktionstest erforderlich, solange Registermapping/Elektrik unverändert bleiben.
