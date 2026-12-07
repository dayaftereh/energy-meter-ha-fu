# G18 – Home Assistant REST-Client und DataUpdateCoordinator

**Datum:** 2026-12-07 – Roadmap-Aufgabe 3 abgeschlossen (offline verifiziert).

## Implementiert

- `custom_components/energy_meter_ha_fu/client.py`: asynchroner und ausschliesslich lesender HTTP-Client mittels des von Home Assistant verwalteten `aiohttp.ClientSession`-Objekts. Aktiv sind `GET /api/v1/info`, `GET /api/v1/devices` und `GET /api/v1/measurements`.
- Die Antworten werden auf API-Version 1, bekannte Treiber, Slot-IDs, Device-ID-Konsistenz, Messfeldstruktur und gueltige Statuswerte kontrolliert. Nicht erreichbare Gateways und Zeitueberschreitungen erzeugen eigene Verbindungsfehler; HTTP- und Datenformatfehler eigene API-Fehler.
- `custom_components/energy_meter_ha_fu/coordinator.py`: gemeinsamer `DataUpdateCoordinator` pro Gateway, reguläres HTTP-Messwert-Polling **alle 15 Sekunden**. Die auf dem RP2040 vorgehaltenen RAM-Messwerte werden gelesen, ohne neue Modbus-RTU-Zyklen anzustossen.
- Geraeteinventar wird beim ersten Abruf und danach alle vier erfolgreichen Aktualisierungen neu abgefragt (regulaer etwa jede Minute). Firmware-Info wird beim ersten Abruf geholt. Dynamische HA-Entity-Erstellung folgt separat in Roadmap-Aufgabe 5.
- Verbindungs-/API-Fehler werden als `UpdateFailed` an HA gemeldet, der letzte erfolgreiche Datensatz bleibt beim Coordinator erhalten, aber `last_update_success` zeigt einen Ausfall an. `reading()` liefert bei fehlendem, `stale` oder `unknown` Messwert `None` und **niemals eine erfundene Null**.
- Die geplanten Wiederholungsintervalle bei Fehlern lauten 15 s, 30 s, 60 s und maximal 120 s. Bei einer erfolgreichen erneuten Verbindung wird wieder 15 s verwendet; keine eigenstaendigen Timer, Threads oder dauerhaften Hintergrundprozesse.
- `__init__.py` stellt beim Einrichten des Config Entry den gemeinsamen Client und Coordinator bereit und versucht einen Initialabruf. Bei fehlerhafter Initialverbindung wird die Einrichtung als `ConfigEntryNotReady` erneut versuchbar. `async_unload_entry` loest die Referenz auf den Coordinator.

## Tests

`home-assistant/tests/test_client_coordinator.py` prueft mit simulierten aiohttp- und HA-Objekten insbesondere:

- Alle drei Leseendpunkte und deren Request-Folgen, kein Device-`POST`, kein Modbus-Request.
- Geraeteinventar-Refresh alle vier Poll-Zyklen.
- Offline -> HA als nicht verfuegbar -> Wiederverbindung mit letzten valide gelesenen Werten.
- Timeouts, HTTP 500, ungueltige JSON-Struktur, falsche API-Version, fehlerhafte numerische Werte, duplizierte Slots.
- `stale` und `unknown` ergeben keinen Messwert, waehrend eine **wirklich gueltige Null** erhalten bleibt.
- Exponentielles Backoff und Zuruecksetzen auf 15 s nach erfolgreicher Wiederverbindung.
- Setup-/Unload-Lebenszyklus und retrybare Initialeinrichtung.

**Gesamtpruefung:** `python -m unittest discover -s home-assistant/tests -p "test_*.py"`: **41 Tests bestanden** (inklusive bestehender API-Vertragstests, Einheiten- und Config-Flow-Testdoubles).

## Noch nicht implementiert

- Es gibt **noch keine** `sensor.py`-Entities, keinen automatischen Entity-Registry-Abgleich und keine Update-Entitaet. Aufgaben 4–8 folgen.
- Die aktuelle Firmware sendet noch keine mDNS/Zeroconf-Ankuendigung. Aufgabe 7 bleibt offen.
- Ein **echter HA-Core-Runtime-Test auf der produktiven Installation** ist fuer Roadmap-Aufgabe 9 vorgesehen; die Tests der Aufgabe 3 verwenden bewusst keine Live-Home-Assistant-Installation.
- Keine IP-Zuweisung, kein Flash und keine Anpassung der Netzwerkkonfiguration oder laufenden HA-Installation durch diese Aufgabe.

## Vertrauensgrenze

Der REST-Client spricht das unverschluesselte HTTP-Interface eines lokalen Energie-Gateways an. Das ist nur fuer ein kontrolliertes LAN gedacht, niemals fuer einen Internet-Portforward. MAC/Hostname sind Zuordnungsdaten, kein kryptographisches Geraete-Authentifizierungsverfahren. OTA-Signaturen bleiben unabhaengig davon verpflichtend.
