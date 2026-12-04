# G4/G5 Web-Konfiguration und UTF-8 – Live-Abnahme 2026-12-04

## Firmware und Oberfläche
- Firmware **EM-HA-FU-0.7.1**, kompiliert und auf RP2040 UID `E462644007344333` geflasht, Picotool Flash-Verifikation PASS.
- Direkt am Board via W5500 DHCP `192.168.5.200` (100 Mbit/s Full Duplex) auf `http://192.168.5.200/` getestet, NICHT der vorherige USB-Preview.
- Bisher enthielt der eingebettete HTML-Code U+FFFD-Replacement-Zeichen als **Quelldaten**, obwohl HTTP `charset=utf-8` gesetzt war. Nun Unicode-HTML in `web/index.html` als UTF-8, wird mit `python tools/embed_web.py` reproduzierbar nach `src/main.cpp` eingebettet. Quell- und HTML-Syntax sind via Chrome geprüft.
- Browser lieferte `document.characterSet=UTF-8`, vier Messkarten, vier Konfigurationszeilen, 22 Sensorfelder. `GET /` enthält die korrekten Wörter `Geräte konfigurieren`, `Energiezähler`, `Messgröße`; kein U+FFFD im gelieferten HTML. Deutsche Wertbezeichnungen mit Einheiten (Spannung V, Strom A, Wirkleistung W, Scheinleistung VA, Blindleistung var, Netzfrequenz Hz, Energiebezug/Einspeisung kWh, Leistungsfaktor). API-Schlüssel wie `voltage_v` bleiben unverändert.
- DAC-Einträge erscheinen ausdrücklich als `Spannung (vorläufig)`, `Netzfrequenz (vorläufig)` und `Registerzuordnung in Prüfung`.

## Webkonfiguration (zunächst vier Slots)
- `GET /api/v1/config` zeigt Revision, Namen, Slave-ID, Gerätetyp. Jetzt editierbare Formularfelder mit Speichern pro Gerät, keine pauschalen unauthentisierten HTTP-Schreibzugriffe.
- USB-Kommando `cfg web unlock` erzeugt einen hardwarezufälligen 64-Bit-Einmalcode (16 Hex-Zeichen), Gültigkeit 120 Sekunden, nur eine Speicherung; nach fünf falschen Eingaben deaktiviert. Alternative: im Projekt `python tools/unlock_web_config.py` am LLO Desktop Agent.
- Code in die Webseite eingeben, Name (max. 39 UTF-8-Bytes), Slave-ID (1–247) oder Treibertyp (WS100 bzw. DAC1100 V2) ändern, auf `Speichern` klicken. `POST /api/v1/config` akzeptiert ausschließlich einen gültigen Code und prüft Format, UTF-8, Länge, eindeutige Slave-ID und Typ. Alle anderen HTTP-Funktionen bleiben lesend.
- Flash-Commit pausiert Modbus-Polling nur für die Speicherdauer und setzt es danach fort. Bei reinem Namenswechsel bleibt der letzte gültige Messwertcache erhalten; bei ID- oder Typwechsel wird der betroffene Cache zurückgesetzt. **Die physikalische Modbus-Slave-Adresse am Zähler wird NICHT geändert** – nur das Ziel, das die RP2040-Firmware adressiert.
- Konfiguration wird im bisherigen einzelnen EEPROM-Emulationssektor mit Schema 1 und CRC32 gespeichert und auf dem RP2040 nach Neustart geladen. Noch kein A/B-stromausfallsicheres Verfahren, keine 32 Geräte, keine TLS-Verbindung. LAN ist bis zum Umstieg auf HTTPS/geeignete authentisierte Steuerung als vertraulich zu behandeln; kein externes Portforwarding.
- Web-Integrationstest: `POST` ohne Freigabe = HTTP 403 `locked`. Nach USB-Freigabe Name Zähler1 `Küche Test` über das Browserformular gespeichert, `revision=4`. RP2040 neu gestartet, Name `Küche Test` mit korrektem UTF-8 und `revision=4` erneut aus Flash geladen und via nativer W5500-API angezeigt. Mit zweiter Einmalfreigabe Name `WS100-1` wiederhergestellt, `revision=5`. Browser meldet `Gespeichert im RP2040-Flash` und rendert weiterhin vier Messkarten und Konfiguration.
- Sicherheitseinschränkung: USB-Einmalcode wird über unverschlüsseltes HTTP übertragen, ist daher nur für das vertrauenswürdige lokale Netz geeignet. Keine Behauptung vollständiger Produktionssicherheit. Langzeittest, Stromausfalltest und Browser-Validierung bei mehrfachen Clients noch ausstehend.

## DAC1100 V2 (beide Slaves 3 und 4)
- Lesender Live-Test FC04 gegen Registeradressen 0, 6, 12, 18, 24, 30, 48, 1280, 1282, jeweils 2 Register pro Wert, für ID3/4: **18/18 PASS_FC04**, CRC gültig.
- Als big-endian IEEE754 FLOAT32 interpretiert: 0x0000 Spannung ID3 235,037 V, ID4 235,061 V; 0x0030 Frequenz 50,0 Hz auf beiden. 0x0006 Strom, 0x000C Wirkleistung, 0x0012 Blindleistung, 0x0018 Scheinleistung, 0x001E Leistungsfaktor, 0x0500 importierte/0x0502 exportierte Energie ergaben **0.0**. Bei nicht belasteten Zählern ist der Nullwert **kein Nachweis** der korrekten Skalierung, Registerbelegung, Richtung oder Float-Reihenfolge.
- Die Registerstruktur stimmt mit öffentlich beschriebenem *TAC1100*-Protokoll überein, nicht aber mit einer bestätigten **DAC1100 V2**-Herstellertabelle. Das verfügbare DAC1100-Handbuch enthält keine genaue Registertabelle. Daher im produktiven Scheduler weiterhin NUR die beiden verlässlich plausiblen Kandidaten Spannung und Frequenz lesen, beide als vorläufig markiert. Nicht 14 zusätzliche RTU-Requests ohne Nutzen in den 10-s-Zyklus legen.
- Als nächstes mit definierter bekannter Last und dem DAC-Display vergleichen, insbesondere Strom, Wirkleistung und Energiebezug/-einspeisung; Register erst nach Bestätigung im regulären Treiber freischalten.

## Firmware-Smoketest nach V0.7.1
- LAN: DHCP PASS, IP 192.168.5.200, W5500 PHY 0xBF (100M Full).
- 10-s-Modbus-Masterpolling aktiv: Diagnose ID1 11, ID2 8, ID3/4 je 4 erfolgreiche Antworten, keine Timeouts, CRC-Fehler oder Modbus-Exceptions in der neuen Boot-Periode.
- Chrome: `GET /api/v1/config` Revision 5, Name WS100-1; Browserprogramm ohne JS-Syntaxfehler, vollständiger HTML-Body (mehr als 8KiB via 512B-TCP-Teilstücke), vier Messkarten, vier Zeilen, UTF-8 Labels korrekt.
- Gerät wurde im MASTER/Autopoll-Modus belassen, gemäß ausdrücklichem Benutzerwunsch.

## Offen
- DAC unter Last und echte Hersteller-Modbus-Tabelle.
- 32-Slot-/A/B-Flash-Failover, persistenter benutzerdefinierter Poll-Zeitplan.
- Core1 RTU + Core0 LAN, WebSocket/HomeAssistant, Multi-Client-/Reboot-/Power-cut-Tests, authentisierte HTTPS-Konfiguration und Langzeittest.
