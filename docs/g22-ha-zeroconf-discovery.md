# G22 – Zeroconf Discovery im Home Assistant Config Flow

**Stand 2026-12-07:** HA-seitiger Teil von Roadmap-Aufgabe 7 vorbereitet und offline getestet; **RP2040-mDNS-Advertiser fehlt noch**, keine reale Netzwerk-Discovery behauptet.

## Home Assistant

- Die Custom-Integration registriert im `manifest.json` den mDNS/Zeroconf-Servicetyp `_energy-meter._tcp.local.`.
- `async_step_zeroconf(discovery_info)` erzeugt aus der gefundenen Adresse und dem Port einen lokalen HTTP-Endpunkt und verifiziert **lesend** `GET /api/v1/info` und `GET /api/v1/network`.
- Nur ein API-v1-Gateway mit Firmwarekennung `EM-HA-FU-...` und gueltiger MAC-Adresse wird angeboten.
- Die MAC ist die stabile `ConfigEntry.unique_id`; bei erneutem Finden wird der Host des vorhandenen Eintrags aktualisiert anstatt eine doppelte Installation zu erzeugen.
- Die Einrichtung erfolgt **nur nach einem sichtbaren Bestaetigungsdialog** `zeroconf_confirm`, nicht stillschweigend. Deutsche und englische Uebersetzung ist hinzugefuegt.
- Weiterhin vorhanden: manuelle Einrichtung ueber Host/IP ohne mDNS oder feste DHCP-Adresse.

## Firmware-Aufgabe (offen)

Der RP2040/W5500 muss kuenftig im lokalen Multicast-LAN einen Service `_energy-meter._tcp.local.` mit richtigem Port (80), Host/IP und optionalen TXT-Werten (Modell, API-Version, MAC) ankuendigen. Die Firmware-Implementierung muss mit dem vorhandenen W5500-Ethernet-Stack kompatibel sein, stabile Unique IDs bei DHCP-Wechseln behalten und darf die Modbus-Zyklen nicht blockieren. Solange keine Advertisment-Implementierung auf der Hardware laeuft, kann Home Assistant den Zaehlerserver **nicht** automatisch entdecken. Ein mDNS-Repeater/Reflector kann bei VLAN-Grenzen erforderlich sein.

Die TXT-Werte und der mDNS-Name sind nicht vertrauenswuerdig: Die Integration verifiziert stets die lokale REST-API vor einer Einrichtung. MAC-Identitaet ist kein kryptografischer Nachweis; nur signierte OTA-Firmware wird installiert.

## Tests

`home-assistant/tests/test_integration_scaffold.py`: simulierte Discovery eines gueltigen Gateways, erforderlicher Bestaetigungsdialog, stabile MAC/Host-Adresse und Ablehnung von Geraeten mit falscher API-Version. Insgesamt **53/53 Offline-HA-Tests bestanden**.

**Keine** Live-Installation in Home Assistant, kein HA-Neustart und kein Firmwareflash. Die End-to-End-Abnahme im selben LAN bleibt Aufgabe 10.
