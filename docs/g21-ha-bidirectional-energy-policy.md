# G21 – Bidirektionale kWh-Werte und Energiedashboard-Sperren

**2026-12-07 – Software-Pruefung Roadmap-Aufgabe 6.**

## Zaehlertyp WS100-1943

- `energy_import_kwh` und `energy_export_kwh` sind zwei **getrennte** kumulierte Zaehlerstaende (Einheit kWh, HA `device_class: energy`, `state_class: total_increasing`).
- `active_power_w` ist ein **separater** Momentanwert (`device_class: power`, `state_class: measurement`), der je nach Stromrichtung auch **negativ** sein darf. Die Home-Assistant-Integration **tauscht Import/Export bei negativem Momentanwert nicht um**, bildet keine Energiesummen aus Leistung ab und invertiert keine registerseitig definierten Richtungen.
- Ein gueltiger Zaehlwert `0` bleibt `0`; `stale`, `unknown`, Offline und negative kumulative kWh-Werte werden als nicht verfuegbar markiert, nicht als kuenstlicher Nullwert.
- Wiederverbindung nach Offline bewahrt die vom Geraet gelieferte Semantik; HA berechnet die Statistik aus echten Zaehlerstaenden. Ein tatsaechlicher Reset/Rollover ist gesondert gegen das Geraeteverhalten zu pruefen.

## Zaehlertyp DAC1100 V2

Die DAC1100-V2-Register sind weiterhin **provisional**. Noch ungeprueft sind Registerbelegung, Vorzeichen und die physikalische Bezugs-/Einspeiserichtung. Bis diese Werte mit Referenzlast in beiden Richtungen validiert sind:

- Alle DAC-Kandidaten-Entities sind `entity_registry_enabled_default = false` (nicht automatisch aktive Verbraucher-/Einspeisesensoren).
- Die beiden vorlaeufigen DAC-kWh-Entities bekommen **keine HA-Statistikklasse `total_increasing`**.
- Die Integrationssoftware ordnet **keine** negativen Strom-/Leistungswerte automatisch einem Energie-Richtungsregister zu.
- Die Hardware-Richtungsvalidierung gehoert zum spaeteren Inbetriebnahme-/Abnahmetest, nicht zur reinen Plugin-Entwicklung vor Installation.

## Testbeleg

`home-assistant/tests/test_client_coordinator.py`: import/export getrennt, zwei verschiedene Unique IDs, kWh und `total_increasing` ausschliesslich fuer freigegebene WS100-Felder; negative Wirkleistung bleibt als `measurement` erhalten und aendert nicht die kWh-Zaehler; `unknown` bei Energiebezug wird `None` ohne Statistik-Sprung. DAC-Kandidaten bleiben standardmaessig deaktiviert und kWh ohne Statistikklasse.

**Gesamtstand: 51/51 Offline-HA-Tests bestanden.** Kein Flash, kein Home-Assistant-Deploy, kein Netzwerkkonfigurationswechsel.

**Wichtig:** Das ist die Softwareseitige Absicherung von Roadmap-Aufgabe 6. Die echte **negative Zaehlrichtung** (DAC1100 V2, Register-/Vorzeichenvalidierung mit Referenzmessung) ist explizit **noch nicht abgeschlossen** und wird vom Nutzer gesondert am Messgeraet untersucht. Ohne diesen Test erfolgt keine Freigabe als Home-Assistant-Energiedashboard-Zaehler.
