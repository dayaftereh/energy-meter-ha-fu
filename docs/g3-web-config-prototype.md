# G3/G4/G5 erster Gateway-Prototyp (2026-12-04)

## Firmwarestand
`EM-HA-FU-0.6.1` auf RP2040 UID `E462644007344333` mit picotool geflasht und verifiziert, Build PASS. RAM 11.448 Bytes, Firmware 76.588 Bytes. Repo und KiCad-Referenzen ausserhalb von `energy-meter-ha-fu` nicht veraendert.

## Ethernet / DHCP
- W5500 Version 0x4, SPI-Test PASS. PHY meldet abwechselnd `LINK=UP` (0xBF) und `LINK=DOWN_OR_UNKNOWN` (0xBA). Es wurde **keine DHCP-Lease und keine nutzbare IP-Adresse** beobachtet.
- DHCP wird bei Link UP begonnen, der Firmware-Prototyp wiederholt fehlgeschlagene Versuche fruehestens nach 60 Sekunden statt nur einmalig zu probieren. Versuch mit `net` bei PHY UP: `NET DHCP START` gefolgt von `NET DHCP NO_LEASE`; bei PHY DOWN: `NET SKIP LINK_DOWN`. DHCP-Timeout 2,2 s, Antwort-Timeout 0,8 s.
- Laufender DHCP-Aufruf kann den kooperativen Single-Core-Poller momentan blockieren. Link-Debouncing, Lease-Recovery, DHCP-/Ethernet-Paketdiagnose, Core-Trennung und Timeoutverhalten noch offen.
- Windows Desktop (nur Diagnosekontext) hatte Netzadapter Ethernet IPv4 192.168.5.27; daraus folgt **nicht**, dass W5500 im selben Netz oder korrekt verkabelt ist.
- Naechste Pruefung vor Live-HTTP-Abnahme: RJ45/Link-LED und Gegenport/Switch, Netz/Segment, DHCP-Server, Versorgung/PHY, stabile W5500-Linkanzeige; nicht ungeprueft eine statische IP festlegen. Auf Netzspannungsseite nichts veraendern.

## HTTP / Web-App
- Auf Port 80 kompilierter **lesender** HTTP-Prototyp, HTML/CSS/JavaScript als Firmware-Asset, kein CDN, keine Microcontroller-seitige Messwerthistorie.
- Routen: `GET /`, `GET /index.html`, `GET /api/v1/info`, `GET /api/v1/devices`, `GET /api/v1/measurements`, `GET /api/v1/config`.
- Dashboard liest alle 10 s den aktuellen RAM-Cache, ohne selbst Modbus-Anfragen ausloesen zu koennen. JSON gibt Werte als Zahlen oder null sowie `ok`, `stale`, `unknown` und Alter in ms aus.
- `/api/v1/config` ist **read_only** und meldet das derzeitige Limit 4. Nicht-GET erhaelt 405. Kein Schreibendpunkt, keine Authentisierung, kein WebSocket und keine Home-Assistant-Integration vorhanden.
- HTTP konnte aufgrund fehlender IP/DHCP-Lease **nicht ueber das LAN getestet** werden. Build/USB/Modbus-Smoketest PASS, das ist noch keine Web-Abnahme. Kein Internet oder Port-Forwarding.

## G5 – erprobte vorlaeufige Flash-Konfiguration
- Arduino-Pico EEPROM-Emulation: 4 KiB End-of-Flash-Bereich, `SavedConfig` mit Magic, Schema 1, 4 Slots, Revision, Slave-ID 1..247, Modelltyp `ws` / `dac`, Kurzname bis 39 ASCII-Zeichen, CRC32.
- Eingaben nur lokal ueber USB, und nur bei gestopptem Poller. `cfg list`, `cfg set <slot1..4> <slave1..247> <ws|dac> <name>`, `cfg save`.
- Auf doppelte IDs, ungueltige Typen/Zeichen und Laenge wird geprueft. `cfg set` aendert nur RAM; `cfg save` speichert bewusst im Flash. Nicht bei jeder Messwertaktualisierung in Flash schreiben.
- Hardwaretests: doppelter Slave 2 in Slot 1 wurde mit `ERR CFG_DUPLICATE_SLAVE` abgewiesen. Namensaenderung in RAM funktionierte. Standard-Konfiguration wurde mit Revision 1 gespeichert und nach App-Neustart validiert. Temporarer Testname `TestName` in Revision 2 gespeichert, nach Neustart korrekt geladen, danach Name `WS100-1` in Revision 3 wiederhergestellt und gespeichert. Verifikation nach erneutem Firmware-Flash: Revision 3, vier unveraenderte IDs und Standardnamen; alle geprueft.
- **Wichtige Einschraenkung:** Nur vier Slots implementiert, nicht die geplanten 32. Noch keine A/B-Generationen oder Stromausfallschutz beim Flash-Schreiben (ein einzelner EEPROM-Emulationssektor), keine authentisierte Web-Konfiguration und keine konfigurierbaren Poll-Intervalle. Power-cut-Tests stehen aus; bei Schreibunterbrechung kann `CFG DEFAULTS` statt der letzten Konfiguration geladen werden.
- Konfigurationsaenderungen ueber USB muessen durch Busstopp `poll off` gesichert werden. Die Web-App zeigt die Metadaten bislang nur an.

## Noch ausstehende Gates
1. DHCP/PHY stabilisieren, anschliessend echte HTTP-GETs von einem LAN-Client pruefen (Inhalt, JSON, Geschwindigkeit, Client-Reconnect).
2. WebSocket-Streaming implementieren, Core1 fuer RTU und Core0 fuer Netzwerk mit konsistenter Snapshot-Uebergabe.
3. Konfiguration auf bis zu 32 Slots erweitern, A/B-Flash-Persistenz, Eingabesicherung, Authentisierung/Schreibberechtigung, Web-Editieren und Neustarttests.
4. DAC1100 exakte Registermap, Signierung/Energie-Richtung und Lasttest; Home Assistant Integration auf Basis stabilem API-Schema.

**Firmware-Endzustand nach Tests:** Version V0.6.1 installiert, nach `poll off` passiver LISTEN-Modus; bei Firmware-Neustart startet automatisch read-only Polling.
