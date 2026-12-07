# G21 – Bidirektionale kWh-Werte und Energiedashboard-Sperren

**2026-12-07 – Software-Pruefung Roadmap-Aufgabe 6.**

## Zaehlertyp WS100-1943

- `energy_import_kwh` und `energy_export_kwh` sind zwei **getrennte** kumulierte Zaehlerstaende (Einheit kWh, HA `device_class: energy`, `state_class: total_increasing`).
- `active_power_w` ist ein **separater** Momentanwert (`device_class: power`, `state_class: measurement`), der je nach Stromrichtung auch **negativ** sein darf. Die Home-Assistant-Integration **tauscht Import/Export bei negativem Momentanwert nicht um**, bildet keine Energiesummen aus Leistung ab und invertiert keine registerseitig definierten Richtungen.
- Ein gueltiger Zaehlwert `0` bleibt `0`; `stale`, `unknown`, Offline und negative kumulative kWh-Werte werden als nicht verfuegbar markiert, nicht als kuenstlicher Nullwert.
- Wiederverbindung nach Offline bewahrt die vom Geraet gelieferte Semantik; HA berechnet die Statistik aus echten Zaehlerstaenden. Ein tatsaechlicher Reset/Rollover ist gesondert gegen das Geraeteverhalten zu pruefen.

**Live-Nachweis 07.12.2026:** WS100-1 (m1) nach Umkehr der Stromrichtung: Strom -0,141 A / -0,132 A, Wirkleistung -11 W / -9 W, Energiebezug konstant 0,640 kWh und Einspeisezaehler von 0,000 auf 0,010 kWh gestiegen. Damit ist die negative Richtung mit separater Exportzaehlung funktional bestaetigt (keine metrologische Langzeitfreigabe). Details: [G24 WS100 bidirektionaler Live-Test](g24-ws100-1943-bidirectional-live-validation-2026-12-07.md).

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


**DAC-4 Zwischenstand 07.12.2026:** Bezugsrichtung an Slave 4 live beobachtet: Strom +0,106/+0,105 A, Wirkleistung +8,535/+8,646 W, Bezugszaehler stieg von 0,000 auf 0,001 kWh, Einspeisezaehler blieb 0,000 kWh. DAC-3 Einspeisung ist noch offen; DAC-Profil insgesamt weiterhin provisional. Details: [G25](g25-dac1100-v2-positive-import-live-validation-2026-12-07.md).


**DAC1100 V2 Richtungsnachweis 07.12.2026:** DAC-4 Bezug (positive Wirkleistung und steigender Bezugszaehler) sowie DAC-3 Einspeisung (negative Wirkleistung, steigender Einspeisezaehler) sind live bestaetigt. Der Strom an DAC-3 war trotz negativer Wirkleistung positiv; sein Vorzeichen ist deshalb **nicht validiert**. Firmware-Quellversion 1.3.5-ota markiert nur Leistungsrichtung und Import/Export-Energie als direction_verified, andere Werte bleiben provisional. [Messprotokoll G26](g26-dac1100-v2-bidirectional-firmware-build-2026-12-07.md).
