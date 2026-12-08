**Home Assistant Entwicklungsplan:** Die naechsten zehn priorisierten Aufgaben mit Abnahmekriterien, Tests und der Trennung zwischen Mock-Entwicklung und echter Hardware-Inbetriebnahme stehen in [home-assistant/README.md](home-assistant/README.md). Der Plan ist eine Aufgabenliste; die Integration ist noch nicht implementiert.

**Open Source:** Originale Projektbeiträge stehen unter der [MIT-Lizenz](LICENSE). Ausnahmen und Rechteprüfung für Fremdbibliotheken, Herstellerdatenblätter und 3D-Modelle: [Third-Party Notices](THIRD_PARTY_NOTICES.md). Der erste GitHub-Release-Checker für signierte OTA-Pakete ist dokumentiert in [G13](docs/g13-open-source-github-release-updates.md); derzeit ist noch kein stabiles GitHub Release verfügbar. Die Updateprüfung läuft bislang hostseitig, noch nicht in der Firmware-Weboberfläche.

# Energy Meter HA-FU - Gemeinsames Produktrepository

![Energy Meter Logo](assets/branding/energy-meter-logo-preview.png)

**Energy Meter HA-FU:** Ethernet / Modbus RTU / Home Assistant. Die SVG-Originale, kompakte Browser-Icons und alternative Bridge-Grafik liegen im [Branding-Verzeichnis](assets/branding/README.md).


**Monorepo-Stand 2026-12-05:** Firmware + Weboberflaeche + REST/OTA, KiCad RC0.6.58 mit Gerber/STEP/BOM und FreeCAD-Konstruktionen, dokumentierte Release-Artefakte sowie vorbereitetes Home-Assistant-Projektverzeichnis. Dies ist das **eine zentrale Entwicklungsrepository**, nicht zwei unabhaengig zu pflegende Kopien.

| Bereich | Zweck |
| --- | --- |
| [firmware/](firmware/) | Eigenstaendiges PlatformIO-Projekt fuer RP2040/W5500, stabile Firmware und signiertes REST-OTA-Labor |
| [hardware/kicad/](hardware/kicad/) | KiCad-Schaltplaene, PCB, Libraries und originale RC0.6.58-Fertigungs-ZIPs |
| [hardware/component-database/](hardware/component-database/) | Projektspezifische Bauteilsymbole, Footprints und 3D-Modelle |
| [hardware/config/](hardware/config/) | Kontrollierte PCB-Design-/Lagenregeln und GND-Ausnahme |
| [hardware/cad/](hardware/cad/) | FreeCAD-Stencilaufnahme (FCStd) sowie STEP/STL und parametrische Konstruktionsskripte |
| [hardware/releases/RC0.6.58/](hardware/releases/RC0.6.58/) | Aus Komplettpaket extrahierte STEP-Baugruppe, 4L-Blank-PCB, BOM, Pick-and-Place und Freigabeprotokolle |
| [hardware/docs/](hardware/docs/) | Unveraenderter Quellenstatus inklusive **NOT_FOR_PRODUCTION_HOLD** |
| [home-assistant/](home-assistant/) | Vorbereitung der nativen Integration; Implementierungsdetails folgen nach Zielsystem-Besprechung |
| [releases/](releases/) | Stabile und signierte experimentelle OTA-/USB-Firmwarepakete |
| [docs/](docs/) | API, Flash-Layout und Entwicklungs-/Abnahmepruefungen |

**Hardwarefreigabe:** RC0.6.58 ist ein vorhandener Release-Kandidat, aber **nicht serienfertigungsfreigegeben**. Details siehe [G11 Konsolidierung](docs/g11-monorepo-consolidation.md) und [Produktions-HOLD](hardware/docs/NOT_FOR_PRODUCTION_HOLD.txt).

**Firmware-Build:** vom Repository-Root aus powershell -ExecutionPolicy Bypass -File tools/monorepo_build.ps1 -Target all oder im Unterordner firmware/ mit python -m platformio run (stabil) und python -m platformio run -c platformio_ota_lab.ini (signiertes OTA-Labor).

**OTA:** Vier signierte reale REST-Updates bis **EM-HA-FU-1.3.4-ota** erfolgreich getestet; Dokumentation [G10](docs/g10-ota-live-rest-e2e.md). Automatisches Rollback bei einer formal gueltigen, aber defekten Firmware sowie Power-Cut-Tests bleiben offen; **noch kein Einbau ohne zugaenglichen USB-/BOOTSEL-Rettungsweg**. Der alte Release-Tag v1.2.3 bleibt historisch erhalten.

**Home Assistant:** Integration noch nicht installiert. Nachfolgende Anforderungen und tatsaechliches Zielsystem werden vor der Implementierung geklaert.

---

## Historische Projektentwicklung und Releasenotizen

Die folgenden alten Releasenotizen nennen teils noch Pfade vor der Monorepo-Umstellung. **Aktuelle Pfade und Build-Befehle stehen oben und in G11.**

> **Experimenteller OTA-Entwicklungszweig (Stand 2026-12-05):** Die reale RP2040/W5500-Platine wurde einmalig über USB auf V1.3.0-ota gebracht und anschließend viermal erfolgreich über signierte REST-Updates bis **EM-HA-FU-1.3.4-ota** aktualisiert. Aktuell 4 Zähler, DHCP, A/B-Config Revision23 erhalten, Error-LED HEALTHY. Details, Aufruf der REST-API und Signierung: [G10 – OTA-Hardwaretest](docs/g10-ota-live-rest-e2e.md). Automatischer Recovery-Bootslot bei defekter *gültig signierter* Firmware und physischer Power-Cut-Test **noch offen**; daher keine Freigabe für dauerhaften Einbau ohne Rettungszugang. Stabiler Release bleibt `main` / `v1.2.3`.
# Energy Meter HA-FU — Release V1.2.3

**Status: Software-V1 für die zwei unterstützten Zählermodelle abgeschlossen (Stand 2026-12-04).** Dieses Repository enthält die RP2040-Firmware, die lokale Web-HMI mit REST-API und einen versionierten Snapshot des KiCad-Hardwareprojekts. Home Assistant wird **erst am endgültigen Einsatzort** über die HTTP-API angebunden; es ist derzeit weder als Gerätetreiber noch als WebSocket-/MQTT-Komponente in der Firmware enthalten.

## Bewusst begrenzter Funktionsumfang

**Es werden genau diese zwei Zählerfamilien unterstützt:**

| Modell | Modbus-Gerätetreiber | Status |
| --- | --- | --- |
| B+G E-Tech WS100-1943 | `ws100_1943` | Im Echtbetrieb getestet; unter Netzteil-Last bei Slave-ID 1 ca. 9 W gemessen |
| DAC1100 V2 | `dac1100_v2_candidate` | Kommunikation und Spannungs-/Frequenz-Plausibilität bestätigt; Register-Mapping für Leistung, Energie und Vorzeichen noch nicht unter bekannter Last validiert |

**Keine generische Modbus-Registerkonfiguration.** Andere Sensortypen werden bei Bedarf durch gezielt implementierte, getestete Treiber nachgerüstet. Die bestehende Firmware soll nicht für beliebige Zähler dynamisch registerweise konfigurierbar werden.

**Maximal 32 Geräte**, Modbus-Slave-IDs **1–247**, frei und **nicht fortlaufend** wählbar (z. B. 1, 7, 23, 100). Jede aktive Slave-ID muss einmalig sein; leere Slots werden nicht abgefragt. 32 Geräte sind eine Konfigurationsgrenze, **keine Zusage**, dass alle bei 9600 Baud in einem festen 10-Sekunden-Zyklus aktualisiert werden.

## Aktueller Betrieb

- **Firmware:** `EM-HA-FU-1.2.3`, RP2040 + W5500 + RS485 / Modbus RTU (9600, 8N1).
- **Browser:** `http://192.168.5.200/` — aktuelle **DHCP-Adresse des Testaufbaus**, kann sich durch DHCP oder statische Konfiguration ändern.
- **HMI:** Tabs für Messwerte, Geräteverwaltung und formatierte API-Dokumentation, DE/EN, eigene Bestätigungsdialoge und Action-Icons.
- **Geräteverwaltung:** Hinzufügen/Ändern/Löschen und automatische Persistenz in zwei A/B-Flash-Sektoren (CRC + Commitmarker, Schema 3).
- **Netzwerk:** DHCP/statische IPv4, Maske, Gateway, DNS, unveränderliche MAC-Anzeige; Notfallreset über **physische USB-Konsole:** `net dhcp reset`.
- **Health:** Error-LED GP19/D26 zeigt Heartbeat, Netzwerkfehler, Modbus-Fehler und länger fehlende Modbus-Daten.
- **REST-API:** `GET /api/v1/info`, `/devices`, `/measurements`, `/config`, `/network`, `/docs.md`, `POST /api/v1/config` und `/network`; detailliert in [docs/api-v1.md](docs/api-v1.md).
- **Sicherheit:** HTTP-Konfiguration im vertrauenswürdigen lokalen LAN **ohne Authentifizierung oder TLS**. Keinesfalls ins Internet weiterleiten.
- **Firmware-Build:** `python -m platformio run`; `tools/check_flash_layout.py` sichert die für A/B reservierten Flash-Sektoren. `board_upload.maximum_size` nicht eigenmächtig ändern.
- **Hardware/KiCad:** [hardware/kicad/README.md](hardware/kicad/README.md) mit Schematic, PCB, Libraries, 3D-Modellen und RC0.6.58-Fertigungsdaten.
- **Release- und Übergabecheckliste:** [docs/release-v1.2.3-handover.md](docs/release-v1.2.3-handover.md).

## Bekannte Grenzen (bewusst außerhalb von V1)

1. Die negative Leistungsrichtung/Import-Export-Unterscheidung ist noch nicht an beiden Typen abschließend verifiziert; beim DAC1100 V2 sind die Kandidatenregister noch unkalibriert.
2. Vereinzelt verzögerter DHCP-Lease und Modbus-Timeouts unmittelbar nach dem Start, mit beobachteter Selbst-Erholung; Langzeittest und physischer Power-Cut-Test offen.
3. Kein WebSocket, MQTT, Home-Assistant-Autodiscovery oder Installations-Assistent. Home Assistant wird am Zielort zunächst über die REST-API integriert.
4. Nicht mehr als 32 Slaves geplant; bei hoher Belegung ist ein längerer tatsächlicher Refresh-Zyklus möglich.

---

## Historische Entwicklungsnotizen

Die folgenden früheren Abschnitte dokumentieren Entwurfsstände und Tests. **Bei Widersprüchen gilt die vorstehende V1.2.3-Release-Definition**; nicht jedes dort beschriebene Architekturziel ist Bestandteil der Firmware.

# Energy Meter HA-FU

Stand: 2026-12-04 | Hardware RC0.6.58 | Live-Firmware EM-HA-FU-0.1.0

## 1. Ziel und Status

Universelles, konfigurierbares Modbus-RTU-Energie-Gateway auf der bestehenden RP2040-Platine mit W5500 Ethernet, DHCP, eingebetteter Web-App, REST und WebSocket. Mehrere bidirektionale Zaehler unterschiedlicher Typen koennen ohne Firmware-Neubau hinzugefuegt, benannt und abgefragt werden, sofern ein passender Treiber bereits enthalten ist. Home Assistant ist ein spaeterer API-Client. Dieses Dokument ist die Architekturplanung, nicht der Nachweis einer bereits implementierten Web-App.

## 2. Verifizierter Ausgangspunkt (04.12.2026)

- Projekt: C:\ASH\Workspace\Projects\energy-meter-ha-fu
- Historische Referenzen (unveraendert): ../energie-meter-rp2040/ (KiCad RC0.6.58), ../energie-meter-rp2040/Firmware_BoardTest_Unified/ (Werkstattfirmware), ../Energy Meter/ (separate Anwendungen).
- RP2040 UID E462644007344333; USB COM12 (dynamisch), USB-Konsole 115200.
- 16 MiB Flash laut Picotool; RP2040 264 KiB SRAM. PlatformIO meldete 262144 Bytes nutzbaren RAM im bisherigen Build.
- GPIO8 UART1 TX, GPIO9 RX, GPIO10 DE//RE (HIGH TX, LOW RX). J5: 1 A+, 2 B-, 3 GND, 4 Schirm. R44 optional 120 Ohm, R45/R46 optional 680 Ohm Bias laut Standard-BOM DNP; Bus-Topologie und Isolation pruefen.
- W5500 SPI0: GP4 MISO, GP5 CS, GP6 SCLK, GP7 MOSI, GP20 INT, GP21 RESET.
- Firmware EM-HA-FU-0.1.0, Git 3115e53: Build PASS, 9572 Bytes RAM, 62776 Bytes Flash; Picotool load/verify PASS, Boot und USB-Status PASS.
- Modbus 9600 8N1, vier vom Benutzer konfigurierte IDs. FC03, Adresse 0, Anzahl 2: vier Antworten mit gueltiger CRC, keine Timeouts:

| ID | Typ | RTU-Antwort hex | Register 0/1 |
|---|---|---|---|
| 1 | B+G E-Tech WS100-1943 | 01030400000000FA33 | 0000 / 0000 |
| 2 | B+G E-Tech WS100-1943 | 02030400000000C933 | 0000 / 0000 |
| 3 | DAC1100 V2 | 03030400005BEE628F | 0000 / 5BEE |
| 4 | DAC1100 V2 | 04030400005BED544E | 0000 / 5BED |

Registerbedeutung noch nicht verifiziert. Benutzer meldete keine Last bzw. Nullanzeigen. UART1 interner Test und CRC-Selbsttest PASS. W5500 SPI PASS, Ethernet-Link wechselte zwischen UP und DOWN, DHCP NO_LEASE; Netzwerk-End-to-End noch OFFEN. Nach Test ROLE=LISTEN, keine Zaehlerparameter geschrieben. Historische zweite Platine hatte kalte Loetstelle U5 Pin 4 DI; repariert laut Referenzdokumentation.

## 3. Architektur (Entwurf)

RS485-Zähler -> Modbus scheduler -> driver registry -> normalized snapshots -> REST/WebSocket -> Browser / Home Assistant.

- Core 0: W5500 exklusiv, DHCP/Link-State, nichtblockierender HTTP/WebSocket-Server, statische Assets, API, Konfigurationsvalidierung und koordinierte Flash-Speicherung.
- Core 1: UART1 exklusiv, ein RTU-Request gleichzeitig, zeitgesteuerter Polling-Scheduler, Treiber und Fehlerstatistik. Keine Netzwerkzugriffe.
- Core-uebergreifend: begrenzte Queue fuer Konfigurationsupdates, atomar publizierter konsistenter Snapshot (Mutex oder Double Buffer mit klarer Ownership); keine UART-/Netzwerkzugriffe aus dem falschen Core. Keine Locks ueber I/O oder Flash halten.
- Watchdog/Fault-Recovery, Boot mit validierter Konfiguration, kein unbeabsichtigtes Modbus-Schreiben. Konfiguration kann auch ohne Netzwerk/Zaehler ueber USB diagnostiziert werden.
- Speicherbudget statisch begrenzen; keine unbegrenzten JSON-Strings, Requests oder Clientqueues. W5500 besitzt 8 Hardware-Sockets; HTTP/WS-Clients und DHCP-/Reserve-Sockets explizit budgetieren. Ziel fuer MVP: 2 WS-Clients plus HTTP, erst nach Lasttest erhoehen.

## 4. Dynamische Geraetekonfiguration

Vorschlag: maximal 32 konfigurierte Zaehler fuer MVP, keine feste Bindung an IDs 1..4. Modbus-Unicast 1..247, aber 247 Adressen sind keine Zusage fuer 247 physische Geraete; RS485-Last, Topologie, Leitung, Terminierung, Baudrate, RAM und Abfragezeit begrenzen die reale Anzahl. Erweiterung nach Messung.

Jeder Datensatz hat stabile lokale device_id (nicht Slave-Adresse oder Anzeigename), slave_id (1..247, eindeutig pro Bus), driver_type aus Treiberkatalog, frei waehlbaren UTF-8-Kurztext name (Vorschlag max. 48 Bytes), enabled, poll_interval_ms (Vorschlag 1000), optionale Standort-/Richtungsmetadaten. Globale Busparameter 9600 8N1; alle Teilnehmer muessen kompatibel sein. Geraetedeaktivierung, Bearbeiten, Loeschen, Testlesen. Konfigurationsrevision gegen konkurrierende Aenderungen; ungueltige/doppelte IDs ablehnen.

Beispiel (Namen nur Platzhalter, keine bestaetigte Zuordnung):
```json
{
  "schema_version": 1,
  "revision": 1,
  "bus": {"baud": 9600, "data_bits": 8, "parity": "none", "stop_bits": 1},
  "devices": [
    {"device_id":"m001","slave_id":1,"driver_type":"ws100_1943","name":"Spuelmaschine","enabled":true,"poll_interval_ms":1000},
    {"device_id":"m002","slave_id":2,"driver_type":"ws100_1943","name":"Waschmaschine","enabled":true,"poll_interval_ms":1000},
    {"device_id":"m003","slave_id":3,"driver_type":"dac1100_v2","name":"Trockner","enabled":true,"poll_interval_ms":1000},
    {"device_id":"m004","slave_id":4,"driver_type":"dac1100_v2","name":"Ofen","enabled":true,"poll_interval_ms":1000}
  ]
}
```
IDs 14/15 etc. werden genauso konfiguriert. Aenderung von slave_id in der Web-App aendert nur die Zieladresse im Gateway, NICHT die physische Adresse im Zaehler. Physische Adressvergabe bleibt ein getrenntes, bewusst autorisiertes Inbetriebnahmeverfahren; keine Broadcast-/Register-Writes im MVP.

## 5. Persistenz und Flash

Die 16 MiB externen QSPI-Flash bieten Platz fuer Firmware, Web-Assets und Konfiguration. Aktuell board_build.filesystem_size=0MB, also noch kein reservierter FS-Bereich; vor Implementierung die tatsaechliche Arduino-Pico-Flash-/Linkeraufteilung pruefen. Vorschlag: 1 MiB LittleFS fuer Konfiguration und optionale Dateien; Web-App als komprimierte, versionierte Firmware-Assets, damit sie auch bei defekter Konfiguration verfuegbar bleibt. Keine Annahme eines vorhandenen OTA-Slots. Konfiguration beim Update erhalten, Layout explizit testen.

- Zwei Konfigurationsgenerationen A/B mit schema_version, revision, Laenge und CRC32, jeweils erst nach komplettem Schreiben/Lesen und Validierung aktivieren; beim Boot hoechste gueltige Revision nutzen. Keine Annahme, dass ein Dateisystem allein jede Stromunterbrechung uebersteht.
- Factory defaults bei beiden ungueltigen Generationen; sichtbare Diagnose, sichere Bus-Stilllegung bei fehlender Konfiguration.
- Nur bei ausdruecklichem Speichern und tatsaechlicher Aenderung schreiben, keine sekundenweisen Messwerte im Flash; Wear-Limit, Debounce, optionaler JSON-Export/Import ohne Geheimnisse.
- RP2040 XIP-Flash-Schreiben stoppt/koordiniert beide Cores gemaess SDK/Core-API; vor Save laufenden RTU-Request abschliessen, Core1 pausieren/quittieren, Watchdog/Netzwerk-Latenz beruecksichtigen. Reboot-/Power-cut-Test obligatorisch.
- Keine automatische Historien-Datenbank im MCU; Langzeitdaten in Home Assistant oder externem Server.

## 6. Modbus-Treiber und Scheduler

Treiberkatalog: ws100_1943 und dac1100_v2; weitere Typen durch Firmware-Erweiterung. Registermaps aus exakter Herstellerdokumentation inkl. FC03/FC04, Null-/Eins-basierter Adresse, Datentyp, Signedness, Byte-/Wordorder, Einheit, Faktor und Fehlerwert. Keine Dekodierung nach Vermutung. Gruppierte zusammenhaengende Register lesen, CRC/Slave-ID/FC/Bytecount pruefen. Rohdaten-Diagnose separat.

Messwertmodell: voltage_v, current_a, active_power_w (Vorzeichen: Bezug positiv, Einspeisung negativ, nach Hersteller-Richtungsabgleich), optional reactive_power_var, apparent_power_va, power_factor, frequency_hz, energy_import_kwh, energy_export_kwh. Nicht unterstuetzte Werte null, niemals erfundene Null. Energiewerte als kumulative Zaehler; Reset/Rollover separat behandeln.

Round-robin mit Faelligkeitszeiten, pro Teilnehmer Timeout und Backoff, keine Verhungern gesunder Teilnehmer bei Offline-Geraet. Ziel 1 s pro Geraet fuer vier Zaehler nur bei gemessener Buskapazitaet. 9600 8N1: ca. 1.04 ms je Zeichen; FC03 8-Byte Anfrage + 9-Byte Antwort ca. 17.7 ms reine Drahtzeit plus RTU-Pausen und Geraetelatenz. Konservativer Framegap >= 3.5 Zeichen; Timeout/Retry anhand Messung festlegen. Bei mehr Teilnehmern Aktualisierungsrate anzeigen statt unrealistische 1-s-Garantie. Fehlerzaehler, last_ok, sample_age, Timeout/CRC/Exception getrennt.

## 7. Web-App und Netz

DHCP mit stabiler pro Board abgeleiteter/gespeicherter MAC; IP/Link/DHCP-Status per USB. DHCP-Reconnect und Wiederanmeldung der Clients. Optional statische IP und Hostname spaeter; mDNS erst nach Verifikation. Kein Internetzugriff erforderlich; UI lokal aus Flash (HTML/CSS/JS, keine CDN-Abhaengigkeit).
- Dashboard: Karten/Tabelle pro Zaehler, Namen/IDs/Typ, Live-Werte, Bezugs-/Einspeiserichtung, Online/Stale/Offline, letzte Aktualisierung; optional Gesamtsummen nur fuer nicht ueberlappende Messkreise.
- Konfiguration: Liste, Hinzufuegen/Bearbeiten/Loeschen, Typ-Dropdown, ID, Name, Abfrageintervall, Aktiv, Testlesen, Speichern, Export/Import.
- Diagnose: Firmware/UID/IP/Uptime/RAM, Bus-Statistik, Fehler pro Geraet, WebSocket-Clients, Flash-Konfigurationsrevision.
- Zugriffsschutz: keine Portweiterleitung ins Internet. Read API und Admin-API trennen; Admin-Authentisierung vor produktiver Nutzung, Origin-/CSRF-Schutz, Eingabe- und Groessenlimits, keine voreingestellten oeffentlichen Passwoerter. HTTP ohne TLS nur vertrauenswuerdiges isoliertes LAN; bei Bedarf TLS am Reverse Proxy. Keine unautorisierte Konfigurationsaenderung.

## 8. Versionierter Schnittstellenvertrag (Vorschlag v1)

REST JSON /api/v1:
- GET /api/v1/info : Firmware, Board-ID, IP, Uptime, API-Version, Bus-/Systemstatus.
- GET /api/v1/drivers : unterstuetzte Typen und Messwertfaehigkeiten.
- GET /api/v1/devices : aktuelle Geraeteliste mit Konfigurationsrevision.
- GET /api/v1/measurements : kompletter konsistenter Snapshot aller Geraete.
- GET /api/v1/devices/{device_id}/measurements : Einzel-Snapshot.
- GET /api/v1/config ; PUT /api/v1/config : autorisierter validierter Konfigurationsabruf/-save mit erwarteter revision (Konflikt HTTP 409); Fehler HTTP 400/413, keine Teilupdates.
- POST /api/v1/devices/{device_id}/test : begrenzter lesender Kommunikationstest, kein Schreibzugriff auf Zaehler.

WebSocket /ws/v1: nach Connect hello (api_version, boot_id), kompletter snapshot, danach measurement_updates (gebuendelt, monotone seq innerhalb boot_id), config_changed, status, heartbeat. Client reconnect mit Backoff und neuem Snapshot; REST als Fallback. Ping/Pong, begrenzte Framegroesse und Clients; langsame Clients trennen oder neuesten Snapshot statt wachsender Queue senden.

Beispiel (illustrativ, KEINE echten Messwerte):
```json
{
  "type":"measurement_update","api_version":1,"boot_id":"example","seq":42,
  "device_id":"m003","slave_id":3,"driver_type":"dac1100_v2",
  "status":"ok","sample_uptime_ms":12500,"age_ms":15,
  "values":{"voltage_v":230.1,"current_a":0.0,"active_power_w":0.0,
    "energy_import_kwh":null,"energy_export_kwh":null}
}
```
Boot-ID + monotone Zeit bis eine optionale UTC-Zeitquelle synchronisiert ist; keine erfundene Echtzeit. Status ok/stale/offline/disabled/unsupported; bei Ausfall letzte gueltige Werte mit Alter und Qualitaet kennzeichnen, nicht auf 0 setzen. API-Version und stabile device_id bleiben auch bei Umbenennung/Slave-ID-Wechsel konstant.

## 9. Home Assistant

MVP: REST-API als dokumentierte und testbare Basis fuer REST-Sensoren oder eine spaetere eigene Integration. WebSocket ist ein eigener Gateway-Vertrag und wird nicht automatisch von HA als Integration verstanden. Spaeter optional MQTT mit HA Discovery (Broker extern) oder eigene HA-Integration mit WebSocket-Reconnect. Keine MQTT-Implementierung im ersten MVP beschlossen.
Stabile unique_id aus Gateway-ID + device_id + Messgroesse; Name frei aenderbar. HA device_class voltage/current/power/energy/frequency, state_class measurement fuer Momentanwerte und total_increasing fuer nachgewiesen monoton kumulative Import-/Exportzaehler. Availability aus Qualitaetsstatus; kWh getrennt in beide Richtungen. Keine Doppelzaehlung ueber ueberlappende Stromkreise.

## 10. Umsetzung und Abnahme

| Gate | Inhalt | Abnahmekriterium |
|---|---|---|
| G0 | V0.1.0 Hardware | ERLEDIGT: vier FC03-Antworten, Build/Flash/CRC PASS |
| G1 | Registerprofile | Herstellerquellen, FC03/04, Rohwerte gegen Display, beide Richtungen/Einheiten; wiederholte Reads aller vier |
| G2 | Scheduler + Datenmodell | Zyklisch vier Zaehler, Offline-Simulation, Zeitbudget, stabile Messwert-Snapshots |
| G3 | Netzwerk | W5500 Link stabil, DHCP-Lease und HTTP-Roundtrip, Kabel-/DHCP-Recovery |
| G4 | REST + WebSocket + UI | Browser lokal, Live-Update, API-Vertrag, Reconnect, langsamer Client, kein Blockieren der RTU |
| G5 | Konfiguration + Flash | Add/Edit/Delete/Disable, IDs 14/15, doppelte IDs abgelehnt, Neustart und Stromunterbrechung beim Save, Wear-/Layout-Test |
| G6 | Home Assistant + Lasttest | HA-Import/Export, Availability, mehrere Clients, 4 reale und weitere simulierte Teilnehmer bis MVP-Limit, RAM/Stack/Watchdog |

Vorgeschlagene Struktur: src/main.cpp (Komposition), src/modbus/, src/meters/, src/state/, src/net/, src/api/, src/config/, web/, tests/, tools/, docs/. Erst refaktorieren nach G1 und reproduzierbarem Live-Test. Keine bestehenden Originalprojekte aendern, kein ungeprueftes Flashen fremder UID.

## 11. Offene Entscheidungen

- Herstellerregistertabellen und genaue Firmwarevarianten beider Zaehler verifizieren.
- Physische Zuordnung der vier IDs zu Haushaltsgeraeten vom Benutzer festlegen.
- Maximalzahl 32, 1 MiB FS, 1-s-Zielintervall, Core-Aufteilung, API-Namen und MQTT-Option sind Architekturvorschlaege, nicht bereits getestete Zusagen.
- DHCP-/Link-Problem noch zu untersuchen; keine IP-Adresse bestaetigt.
- Keine neue Firmware im Architektur-Schritt geflasht; aktueller Live-Stand bleibt V0.1.0 im LISTEN-Modus.
- Netzspannungsarbeiten nur spannungsfrei bzw. durch Elektrofachkraefte unter geeigneten Schutzmassnahmen.

## G1 progress (2026-12-04)
Live firmware EM-HA-FU-0.2.0: WS100 typed read-only driver and FC04 raw support; verified flash and live tests. See [G1 validation](docs/g1-register-validation.md). G1 remains partial pending DAC1100 exact map and load/direction verification. No cyclic polling yet.

## G2 prototype status (2026-12-04)
Firmware EM-HA-FU-0.3.0: autonomous read-only polling after boot, per-value RAM cache, diagnostics, 250/800ms live trials. Cooperative single-core prototype only; measured WS100 timeouts and stale data prevent G2 acceptance. See [G2 validation](docs/g2-polling-validation.md). Core1/Web/API/configuration not implemented yet.

## G2 block optimization (2026-12-04)
Current tested/verified firmware EM-HA-FU-0.4.1 groups WS100 fields in two six-register FC03 blocks plus two energy reads: 4 rather than 9 requests per WS100, 12 rather than 22 per full four-device scan. DAC fields still candidates. Intermittent WS100 timeouts remain; no G2 reliability acceptance yet. See [block optimization test](docs/g2-block-optimization.md).

## G2 timing diagnostics V0.5.0 (2026-12-04)
Built/flashed and verified per-slave RTU latency + error-category counters (diag/diag trace on|off/diag reset). First ~22s: WS100 IDs1+2 30 OK and 13 zero-byte timeouts, DAC IDs3+4 43 OK and zero errors; no CRC or malformed responses. Cause unresolved; see [timing diagnostics](docs/g2-timing-diagnostics.md). Git clean checkpoint follows.

## G2 conservative polling V0.5.1 (2026-12-04)
User-set 10s update per register group and 150ms gap between completed requests. Flash verified; first ~36s hardware test had 48 OK/0 errors for four meters. Promising but not long-term acceptance. See [10s test](docs/g2-slow-polling-10s.md).

## G2 long stability + G3/G5 prototype (2026-12-04)
154s real 10s-polling test: 229 successful RTU transactions, 0 timeouts, 0 CRC/malformed. See [stability report](docs/g2-stability-154s.md). Firmware EM-HA-FU-0.6.1 includes a read-only HTTP UI/API on port 80, 60s DHCP retry, and USB-only CRC32+EEPROM-persisted configuration (4 slots). Flash/reboot/load verified, duplicate IDs rejected. DHCP has NO_LEASE with intermittent W5500 link; HTTP cannot yet be tested via IP. WebSocket, 32 slots, secure network writes, A/B persistence, dual-core remain open. See [gateway prototype](docs/g3-web-config-prototype.md).

## G3 Browser-QA / Link Diagnose V0.6.4 (2026-12-04)
Firmware V0.6.4 has PHY link debounce, error counters, DHCP retries, volatile PHY mode diagnostic commands, and a read-only configuration panel. W5500 link flaps in 100M auto; 10M half diagnostic kept link up for a short test but DHCP still had NO_LEASE; restored AUTO. Live webpage frontend QA completed in Chrome using loopback USB-backed preview at http://127.0.0.1:8765 (NOT the W5500 HTTP server). Browser showed four meters / 22 fields and config revision 3. Autonomous 10-s Modbus polling stays ON. See [G3 diagnostics](docs/g3-ethernet-browser-diagnostics.md).

## Native W5500 HTTP / DHCP recovery (2026-12-04)
After changing network cable and jack, W5500 DHCP PASS at 192.168.5.200, 100 Mbit/s full duplex. The first Chrome browser test found HTML truncated at 2048B TX FIFO size; firmware EM-HA-FU-0.6.5 now sends 512B chunks with flush and Content-Length. Native Chrome UI rendered four devices and config panel; all four GET API routes returned valid HTTP 200 JSON. Board remains actively polling. See [native G3 recovery QA](docs/g3-native-http-dhcp-recovery.md).

## Webkonfiguration und UTF-8 (2026-12-04)
Aktuelle Firmware EM-HA-FU-0.7.1: Deutsche Messwertbezeichnungen und Einheiten sowie echtes UTF-8 (`web/index.html`, eingebettet durch `python tools/embed_web.py`). Der native RP2040-Webserver auf `http://192.168.5.200/` zeigt vier Zähler und bietet die Bearbeitung von Name, Slave-ID und Treiber. Schutz vor unbeabsichtigten/unauthorisierten LAN-Schreibzugriffen: am RP2040 über USB `cfg web unlock` eingeben oder auf dem LLO Desktop Agent `python tools/unlock_web_config.py` aufrufen; den 16-stelligen Einmalcode innerhalb 120 Sekunden ins Webformular eintragen, dann beim gewünschten Zähler auf Speichern klicken. Die Modbus-Adresse am Zähler selbst bleibt unverändert. Aktuell nur vier Slots und HTTP ohne TLS im vertrauenswürdigen LAN; kein Port-Forwarding. UTF-8-Test `Küche Test` über Browser -> Flash -> Reboot -> Browser bestanden, anschließend Name `WS100-1` wiederhergestellt (Config Revision 5). Die DAC1100-Energiewerte bleiben ohne belasteten Messvergleich ausdrücklich vorläufig. Weitere Details: [G4/G5 UTF-8 und Konfiguration](docs/g4-web-configuration-utf8.md).

## DAC1100 V2 candidate complete nine-field readout (2026-12-04)
Firmware EM-HA-FU-0.8.0 reads 9 DAC candidate values per ID3/ID4 via four FC04 groups (16+16+2+4 registers), retains 10s polling/150ms gaps. On real hardware 64/64 RTU transactions valid, all nine fields per DAC fresh; native Chrome shows 9 fields per card, API marks provisional. Under no load, only voltage ~236V and frequency ~50Hz are plausibility checked, other current/power/PF/energy zeros unverified. Full meter-model V3 and import/export direction need vendor register document and known load/display comparison. See [DAC V3 candidate test](docs/g1-dac1100-v2-driver.md).

## Aktuell: V0.9.2 lokale Geräteverwaltung (2026-12-04)
Der RP2040 läuft mit zehnsekündigem Modbus-Polling im MASTER-Modus und W5500 DHCP unter `http://192.168.5.200/`. Die Weboberfläche verwaltet **bis zu 32 Slots** ohne USB-Freischaltcode: per UI jederzeit Slave-ID (1..247, eindeutig), Name und Typ hinzufügen, ändern oder löschen. Konfiguration Schema 2 mit CRC32, Legacy-Schema-1-Migration und Flash-Speicherung; direkt im Browser live getestet inklusive Neustart. Die beiden DACs heißen korrekt **DAC1100 V2** (9 FC04-Kandidatenwerte; Leistungs-/Energiewerte vorerst nicht unter bekannter Last bestätigt). Schreibzugriffe erfordern einen gleichen Browser-Origin und `X-Local-Config: 1`; kein Benutzerlogin oder TLS – nur im vertrauenswürdigen LAN betreiben, keine Internet-Portfreigabe. Die EEPROM-Emulation ist noch **nicht** stromausfallsicher (kein physisches A/B), und mit 32 aktiven Slaves können 10-Sekunden-Intervalle überschritten werden. Ausführliche Testdokumentation: [G5 lokale Geräteverwaltung](docs/g5-local-dynamic-device-management.md).

## Vorbereiteter DAC1100 V2 Lasttest
Messdaten von ID 3/4 können auf dem LLO Desktop Agent als CSV erfasst werden: `C:\Users\LLO\.platformio\penv\Scripts\python.exe tools\dac_v2_load_test.py --duration 180 --interval 10`. Kein Eingriff in die Elektroinstallation durch das Skript, nur HTTP-Read-only-Abfrage. Daten werden nach `tools/output/` geschrieben (Git-ignoriert). Einheit, Wirkleistung und import/export sind am Zähler unter definierter Last zu prüfen.

## Aktuell: V1.0.1 A/B-Flashtransaktionen (2026-12-04)
Die vorangegangene V0.9.2-Einzelsektor-Konfiguration ist nun durch eine echte **A/B-Konfigurationsspeicherung** mit zwei unabhaengigen 4-KiB-Flash-Sektoren, CRC32 und spaet geschriebenem Commitmarker ersetzt. Der jeweils letzte gueltige Konfigurationsstand bleibt beim Update der anderen Bank erhalten. Migration aus Revision 11, Speichern in beiden Bänken, Reboot und kontrollierte Simulation eines abgebrochenen Schreibvorgangs auf der realen Hardware getestet; beide Bänke danach wieder gueltig, aktuell Revision 16. Kein echter Netzspannungs-/Power-Cut-Test zur Laufzeit des Flashprogramms. Eine automatische PlatformIO-Layoutpruefung (`tools/check_flash_layout.py`) verhindert Firmware-Builds mit verschobener EEPROM-Adresse oder Ueberlappung der Konfigurationssektoren. **Achtung:** `board_upload.maximum_size=16777216` darf nicht ohne Migration geaendert werden, da die Toolchain dadurch `_EEPROM_start` verschiebt. Vollstaendige Ergebnisse: [G5 A/B Flash Validation](docs/g5-ab-flash-transaction-validation.md). Die vier Zähler (WS100 IDs 1/2, DAC1100 V2 IDs 3/4) laufen weiterhin live unter `http://192.168.5.200/`.

## G6 HMI V1.1.0: Tabs, Deutsch/Englisch, API-Markdown (2026-12-04)
Die native W5500-Weboberfläche unter `http://192.168.5.200/` besitzt jetzt die drei Tabs **Messwerte**, **Geräteverwaltung** und **API & Dokumentation**. Der große Live-Status zeigt Online/Verbindungsaufbau/Offline deutlich. Geräte können weiterhin lokal ohne USB-Freischaltcode erstellt, bearbeitet und gelöscht werden; vor dem Löschen erscheint ein eigenes modales Bestätigungsfenster statt des Windows-/Browser-Standarddialogs. Sprachumschaltung Deutsch/Englisch im Header mit Browser-Persistenz. `GET /api/v1/docs.md` liefert die komplette, maschinenlesbare REST-API-Dokumentation als Markdown mit korrektem MIME-Typ; der API-Tab kann den Text anzeigen und als `.md` herunterladen. Quellen `web/index.html` und `docs/api-v1.md`; Einbettung vor dem Build: `python tools/embed_web.py` und `python tools/embed_docs.py`. Firmware V1.1.0 wurde auf Ziel-UID geflasht und in Chrome abgenommen. Testzähler Slave 17 wurde zum CRUD-/Modal-Test kurz angelegt und danach wieder gelöscht; vier Originalgeräte, Config-Revision 20, Polling aktiv. Mehr: [G6 HMI und API](docs/g6-hmi-api-i18n.md). WebSocket, Home Assistant und DAC-V2-Lastvalidierung weiterhin offen.

## G6 HMI Icons und HTML-Markdown V1.1.1 (2026-12-04)
Die native HMI stellt die unveraenderte API-Markdown-Datei jetzt als formatiertes HTML mit Ueberschriften, Tabellen, Codebloecken und Listen dar; der Original-Download unter GET /api/v1/docs.md bleibt. Speicher-, Papierkorb- und Plus-Icons als inline SVG (ohne Font/CDN); Sprachwechsel DE/EN behaelt die Darstellung. Chrome-Abnahme direkt auf 192.168.5.200 erfolgreich, vier Zaehlerslots unveraendert. Nach Neustart DHCP erster Versuch NO_LEASE, zweiter manueller net-Aufruf PASS. Details: [G6 HMI Nachbearbeitung](docs/g6-hmi-icons-rendered-markdown.md).

## G7 Firmware V1.2.3: Netzwerkeinstellungen und Error-LED (2026-12-04)
Unter Geraeteverwaltung koennen DHCP oder eine feste IPv4 mit Maske, Gateway und DNS gespeichert werden. Die MAC-Adresse 02:40:07:34:43:33 ist nur lesbar. Die neue REST-API GET/POST /api/v1/network verwendet den vorhandenen X-Local-Config-Header im vertrauenswuerdigen LAN, keine neue Anmeldung. NetworkSettings sind mit den Zaehlerslots im A/B-Flash-Schema3 gespeichert; Migration von Schema2 ohne Zaehlverlust, getestet durch Wechsel DHCP->statisch (selbe IP 192.168.5.200)->DHCP und Reboot, Revision23. Notfall-USB-Befehl: net dhcp reset. Die aktive Low-Fehler-LED D26/GP19 meldet HEALTHY (langsamer Impuls), NETWORK (2 Impulse), RTU_ERRORS (3 Impulse) und RTU_NO_DATA (schnell). Status in USB/GET network. Der erste DHCP-Versuch schlug bei einzelnen Boots fehl; Retry jetzt nach 10 s fuer die ersten zwei Fehlversuche, danach 60 s. Nach dem finalen Flash wurden am Modbus-Bus vier Timeouts je Slave mit 0 RX-Bytes beobachtet (Sensor-/Bus-Spannungsversorgung oder Verkabelung pruefen); Firmware pollt weiter und zeigt LED_MODE=RTU_ERRORS. Siehe docs/g7-network-configuration-error-led.md. Keine Portfreigabe zum Internet.

## Netzwerkeinstellungen und Error-LED V1.2.3
In Geräteverwaltung können DHCP oder statische IPv4, Gateway, Subnetzmaske und DNS ohne USB-Freischaltcode lokal eingestellt werden. Die MAC-Adresse wird gelesen, nicht verändert. Neue Endpunkte: GET/POST /api/v1/network (JSON-Status und lokale text/plain-Konfiguration), Details unter docs/api-v1.md. A/B-Flash-Schema3 migriert die bestehende Konfiguration ohne Verlust und hält nach Neustart die IP-Einstellung. LED D26/GP19 zeigt Health-Heartbeat, doppelte Netzwerk-, dreifache Modbus-Warnung oder schnelles Blinken bei längerer Datenlücke. Die HMI und beide IP-Modi wurden direkt getestet, anschließend DHCP unter 192.168.5.200 wiederhergestellt. Notfall-Zurücksetzen via USB: net dhcp reset. Siehe docs/g7-network-configuration-error-led.md.

## G8 Erster realer Lastwert und Abnahme-Checkpoint (2026-12-04)
Am WS100-1 (Slave-ID 1) ist laut Benutzer ein kleines Netzteil angeschlossen. Die native RP2040-API meldete live bei Status `ok`: 237,94 V, 0,111 A, 9 W Wirkleistung, 26 VA Scheinleistung, Leistungsfaktor 0,34, 50 Hz. Alle vier konfigurierten Slaves antworten im selben Snapshot, API-Firmware `EM-HA-FU-1.2.3`, DHCP `192.168.5.200`, MAC `02:40:07:34:43:33`, LED `HEALTHY`, Konfigurationsrevision 23. Geräteverwaltung, Netzwerkeinstellungen DHCP/statisch, A/B-Flash, Markdown-API und USB-Fallback `net dhcp reset` sind dokumentiert. DAC1100-V2-Lasttest bleibt verschoben; ein weiterer Reset-Button ist lediglich als mögliche spätere Erweiterung notiert. Dokumentationscheckpoint unter [G8 erster Lastversuch](docs/g8-first-live-load-and-release-checkpoint.md). In diesem Durchgang keine Firmware-/Netzwerkänderung.

## DIN rail mounting adapter

A printable PETG adapter for the Energy Meter PCB is provided in [hardware/cad](hardware/cad/README.md#hutschienen-adapterplatte--energy-meter-ha-fu-v4). The V4 design uses two Delock 65961 DIN rail clips and four Ruthex M3 PCB mounting inserts. RJ45 faces up and Modbus terminals down. FreeCAD, STL and STEP files are included; physical fit validation is pending.
