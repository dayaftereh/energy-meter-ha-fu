# G19 – Home Assistant Sensoren, native Einheiten und Statistikklassen

**Stand:** 2026-12-07 – Roadmap-Aufgabe 4.

## Home-Assistant-Konzept (offizielle Entwicklerdokumentation)

Referenz: https://developers.home-assistant.io/docs/core/entity/sensor/

- `native_value`: Messwert der Sensor-Entity, aus dem RAM-Cache des Coordinators. Keine Netzwerk-Abfrage in dieser Eigenschaft.
- `native_unit_of_measurement`: physikalische Einheit des Rohwerts, beispielsweise `V`, `A`, `W`, `VA`, `var`, `Hz`, `kWh`, oder `None` fuer den dimensionslosen Leistungsfaktor.
- `device_class`: physikalische Bedeutung des Messwerts (z. B. `voltage`, `current`, `power`, `energy`), nur zusammen mit einer von Home Assistant unterstuetzten Einheit.
- `state_class`: `measurement` fuer Momentanwerte und `total_increasing` fuer echte kumulierte Zaehlerstaende (z. B. Energiebezug, Energieeinspeisung), sofern der reale Zaehler dieses Verhalten bestaetigt.
- `suggested_display_precision`: reine Darstellungsempfehlung. Keine Rundung oder Umrechnung des Rohwerts.
- `unique_id`: stabil aus Gateway-MAC, Slave-Slot und Messfeld aufgebaut; **nie** aus DHCP-IP.
- `available`: `False`, wenn der Coordinator nicht erfolgreich aktualisiert werden konnte oder das jeweilige Feld `stale`, `unknown`, nicht vorhanden oder ungueltig ist. Ein echter gueltiger `0`-Messwert bleibt `0`.

### Wichtig: `total_increasing` kann bei faelschlichem Einsatz Statistiken verfälschen

Home Assistant interpretiert fallende Werte von `total_increasing` als potentiellen Zaehlertausch/-reset. Deshalb sind negative kumulierte kWh-Werte nicht zulaessig, und die echten Zaehlerregister muessen vor Energie-Dashboard-Freigabe ueberprueft werden. Nach einem Neustart ohne echten Zaehler-Reset darf ein kuenstlich gemeldeter 0-Wert nicht entstehen.

## Implementierung

Die HACS-kompatible Integration unter `custom_components/energy_meter_ha_fu/` enthaelt jetzt:

- `sensor.py` mit `EnergyMeterSensor(CoordinatorEntity, SensorEntity)`, `SensorEntityDescription`, stabiler Zuordnung zu den einzelnen Slave-Slots sowie per-Sensor-Availability.
- `measurement_schema.json`: installierbare Kopie des kanonischen `home-assistant/measurement_schema.json`; automatisierter Gleichheitstest verhindert unbeabsichtigtes Auseinanderlaufen.
- `__init__.py` mit `async_forward_entry_setups(entry, ["sensor"])` und korrektem Unload ueber `async_unload_platforms`.
- Die 18 Felddefinitionen (9 fuer WS100, 9 provisorische DAC-Kandidaten) enthalten die exakten nativen Einheiten, `device_class`, `state_class` und Dezimalstellen.

Die erste Einrichtung erstellt bei zwei WS100 und zwei DAC1100-V2-Slaves **36 Sensor-Objekte**. Die `DAC1100 V2`-Sensoren sind bis zur realen Validierung `entity_registry_enabled_default=False`. Vorlaeufige DAC-kWh-Zaehler erhalten **keine** `total_increasing`-Statistikklasse und koennen nicht versehentlich als freigegebene Energiezaehler aufgefasst werden.

**Grenze:** Dies ist die initiale, statische Entity-Erzeugung bei Konfiguration. Aktive Erkennung und Registry-Abgleich neuer/geloeschter Slaves waehrend des Betriebs sind Aufgabe 5. Das Gateway-Parent-Device wird dabei ebenfalls explizit registriert.

## Tests

`python -m unittest discover -s home-assistant/tests -p "test_*.py"` – **47 von 47 erfolgreich**, einschliesslich aller vorherigen API- und Coordinator-Tests.

Besonders abgedeckt:

- Alle 18 Einheiten/Device Classes/State Classes im installierbaren Paket stimmen mit dem kanonischen Schema ueberein.
- Eindeutige Entity-IDs fuer 4 Slaves mit insgesamt 36 Messwertfeldern.
- kWh-Energiebezug bleibt `total_increasing` und `0` bleibt ein valider Messwert.
- DAC-Kandidaten standardmaessig deaktiviert und provisorische Energiezaehler ohne Statistikklasse.
- `stale`, `unknown`, Gateway-Offline und negative kumulative kWh-Werte werden als nicht verfuegbar markiert.
- Nichtendliche Zahlen (`NaN`/`Infinity`) werden vom REST-Client als ungültige Werte abgewiesen.

**Kein Produktivdeploy:** Python-Tests nutzen lokale Home-Assistant-Stubs; tatsächlicher HA-Core-Laufzeittest und Installation folgen bei kontrollierter Aufgabe 9.

Quellen:
- https://developers.home-assistant.io/docs/core/entity/sensor/
- https://developers.home-assistant.io/docs/core/entity/
