# G3 Ethernet, Browser und Konfiguration â€“ Diagnose 2026-12-04

## Hardware/Firmware
- Zielplatine RP2040 UID `E462644007344333`.
- Aktueller gebauter und mit Picotool verifizierter Firmwarestand `EM-HA-FU-0.6.4`, 9600 8N1 Modbus-Router mit autonomem 10-s-Polling.
- W5500 Version 0x4, SPI-Test PASS.
- DHCP und HTTP noch **nicht** direkt ueber W5500 erreichbar: Kein Lease/IP. Die Browser-QA unten ist ein explizit ausgewiesener USB-gestuetzter Desktop-Prototyp, nicht der W5500-HTTP-Server.

## Ethernet-Linkdiagnose
- Mit PHY Standard-Autonegotiation (100 Mb/s, full bei Link-Up) schwankte der Link: 14 Momentaufnahmen, 4x UP/10x DOWN. Nach Debouncing mit Firmware V0.6.2: 27 Samples, 11 UP/16 DOWN, 21 Flaps, 0 DHCP-Versuche, da keine 3 aufeinanderfolgenden UP-Sekunden. Die unzuverlaessige Leitung/Autonegotiation ist eine relevante Vorbedingung fuer DHCP.
- V0.6.2+ zaehlt jetzt `LINK_UP_SAMPLES`, `LINK_DOWN_SAMPLES`, `LINK_FLAPS`, `DHCP_ATTEMPTS`. DHCP-Autostart braucht 3 stabile LINK-UP-Samples; faellt eine bereits vorhandene Verbindung 5 Sekunden am Stueck aus, wird die Lease/Socket-Geltung zurueckgesetzt. 60 s Retry fuer erfolglose DHCP-Versuche.
- V0.6.3+ erlaubt rein **volatile** PHY-Diagnose per USB: `phy diag`, `phy mode auto`, `phy mode 10half`, `phy mode 100half`. Implementierung laut W5500 PHYCFGR 0x002E: RST bit7, OPMD bit6, OPMDC[5:3], LNK bit0.
- Versuch mit 10BASE-T Half-Duplex: PHY zeigte `0xC1` (LINK UP, 10Mb/s half) und ueber 14 Sekunden durchgehend stabile Link-Zustaende im zweiten Test. DHCP wurde wirklich gestartet (MAC `02:40:07:34:43:33`) aber antwortete mit `NET DHCP NO_LEASE`. Nach jedem Versuch wurde via `phy mode auto` auf Autonegotiation zurueckgestellt. Es erfolgte **keine dauerhafte 10M-Einstellung**.
- Die Netzwerkursache bleibt offen: Gegenport, Kabel/Magnetics, DHCP-Netz/Server, VLAN/Port-Security und DHCP-Pakete pruefen. Kein willkuerlich zugewiesener statischer IP-Fallback und kein Router-/Switch-Change auf Verdacht.
- Der lokale PC `LLO Desktop` hatte einen Adapter `192.168.5.27/21`, Gateway `192.168.2.1`; ohne Nachweis eines gemeinsamen L2-Segments kann daraus keine gueltige IP fuer das W5500 abgeleitet werden.

## Browser- und UI-Test
- Im Agent-gemanagten Chrome Version 158 eigener Test-Profil gestartet, Browser-ID `br-af0516c3e47bd19d`.
- Statische HTML/CSS/JS-Weboberflaeche stammt direkt aus `src/main.cpp`. Sie wurde als USB-gestuetzte Entwicklungsansicht auf dem LLO Desktop lokal bereitgestellt: `http://127.0.0.1:8765/` (nur auf **diesem PC** erreichbar).
- Entwicklungsserver `tools/dev_usb_web_preview.py` liest periodisch `measurements` vom echten RP2040 via COM-Port/UID `E462644007344333` und stellt damit die **echten aktuellen Modbus-Messwerte** fuer die Browser-Vorschau bereit. Keine fiktiven Sensordaten. Statusbanner weist explizit darauf hin, dass dies NICHT der W5500-Webserver ist.
- Browser-API-Test: vier Zaehlereintraege, 22 Messfelder (9+9+2+2), vier Konfigurationszeilen, revision 3, read_only=true, Dashboard renderte alle erfolgreich. Live-Beispielwerte (nur Snapshot): WS100 IDs1/2 236,89/236,78 V; DAC-Kandidaten 236,658/236,686 V. Durchgehend Auto-Refresh alle 10 Sekunden.
- V0.6.4 erweitert die eingebettete HTML-Oberflaeche um die vorhandene **schreibgeschuetzte** Konfigurationstabelle; IDs, Typen und Namen werden aus `GET /api/v1/config` abgerufen. Browser-Test der Konfigurationstabelle (vier Zeilen) PASS.
- Test-Hilfsdienst ist ein Session-Service (aktuell in der Session ueber einen managed Service gestartet, muss vor Flash gestoppt werden), beansprucht exklusiv COM12; vor weiteren Flashes stoppen, nachher starten.
- `/api/v1/config` am echten W5500 weiterhin nur lesend; keine unauthentisierten schreibenden HTTP-Endpunkte, kein WebSocket. Aktuell vier persistierte Slots. Die angezeigte Revision/Namen im Desktop-Vorschau-Server basieren auf dem am Testtag verifizierten Hardwarezustand, die Vorschau ist nicht selbst die G5-Konfigurations-API.

## Weitere Arbeit und externe Abhaengigkeiten
1. Verkabelung, RJ45-/Switch-Link-LEDs, Portkonfiguration, ggf. PHY/Magnetics elektrisch auf geeigneter Sicherheitsseite pruefen.
2. DHCP DISCOVER/OFFER mit geeignetem Switch-Mirror/Wireshark auf gleichem Segment nachvollziehen; danach IP/HTTP-Endpunkte **vom W5500 selbst** testen.
3. Konfiguration auf bis zu 32 Slots erweitern, A/B-Flashverfahren, authentisierte Web-Editierung und Speicherhaltbarkeit bei Stromausfall.
4. RTU auf Core1 abtrennen, Core0 fuer Net/WS/API; Home Assistant Integration auf stabiler API. DAC1100 Registerwerte weiterhin provisorische Kandidaten.
5. Stundenlanger Modbus- und Netzwerksystemtest fuer Abnahme, nicht nur den erfolgreichen 154-s-Lauf.

## Betrieb
Vom Benutzer wurde Dauerbetrieb der lesenden Modbus-Erfassung freigegeben. Die Firmware geht bei jedem Neustart nach 2s in automatisches Polling; kein dauerhafter LISTEN-Modus mehr erforderlich. Beim Desktop-Preview-Service wird `poll on` gesetzt. Kein Modbus-Register wird geschrieben.

