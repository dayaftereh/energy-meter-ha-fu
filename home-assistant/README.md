Branding: Das eigene Energy-Meter-Icon und Logo werden in custom_components/energy_meter_ha_fu/brand/ mitgeliefert: icon.png, icon@2x.png und logo.png. Home Assistant ab 2026.3 lädt diese Dateien aus der Custom Integration; kein fremdes Home-Assistant-Markenlogo. Die Darstellung in einem echten HA-System ist erst nach Installation testbar.

# Energy Meter HA-FU - Home Assistant Integration

**Status (2026-12-07): Roadmap-Aufgaben 1–6 softwareseitig abgeschlossen; 7/8 mit HA-Discovery und gesperrter Update-Entity vorbereitet; native Integration v0.1.0 besitzt manuellen Config-Flow, REST-Coordinator und die erste Sensorplattform mit korrekten Einheiten. Noch keine dynamische Slave-Registry, noch nicht auf Home Assistant installiert und noch kein Energy Meter im Home-Assistant-Netzwerk.**

Die Integration wird im **oeffentlichen Produktrepository** entwickelt. Die private Home-Assistant-Konfiguration bleibt im separaten, lokalen Home-Assistant-Repository. Produktcode und private Zugangsdaten duerfen nicht vermischt werden.

## Zielbild

Ein Energy Meter RP2040/W5500 wird per Ethernet mit DHCP verbunden. Home Assistant entdeckt den Gateway nach spaeterer Firmware-Ergaenzung ueber **Zeroconf/mDNS**, bietet die Einrichtung an und erstellt fuer die angeschlossenen Modbus-Slaves getrennte Geraete und Sensoren. Alternativ ist eine manuelle Einrichtung per Hostname/IP moeglich. Jeder Sensor erhaelt stabile Unique-IDs sowie die korrekte physikalische Einheit und Statistikklasse. GitHub Releases und signierte REST-OTA-Updates werden spaeter als Home-Assistant-Updatefunktion integriert.

**Wichtig:** Die Gateway-Firmware bietet bereits REST-Messwerte und signiertes REST-OTA. Zeroconf/mDNS existiert auf dem RP2040 noch **nicht**, und die HA-Custom-Integration besitzt bislang **nur Grundgeruest und manuellen Config-Flow**, noch keine Sensoren. Die OTA-Laborversion ist `EM-HA-FU-1.3.4-ota`. Der RP2040 steht aktuell **nicht** im HA-Netzwerk. Ein echtes End-to-End-Abnahmeszenario ist daher spaeter erforderlich.

## Naechste zehn Aufgaben (geordneter Arbeitsplan)

Die Aufgaben bilden den vereinbarten Pfad. Jede Aufgabe bekommt beim Abarbeiten einen eigenen Git-Commit, passende Tests und einen neuen Checkpoint. `[ ]` bedeutet offen; das Anlegen dieser Liste ist **keine** Implementierung.

### 1. Entwicklungsstand und API-Vertrag einfrieren
- [x] Die bestehenden Endpunkte `/api/v1/info`, `/api/v1/devices`, `/api/v1/measurements`, `/api/v1/config` und `/api/v1/ota` anhand `../docs/api-v1.md` als maschinenlesbare JSON-Testfixtures erfassen.
- [x] Antwortfelder, Fehlerfaelle, Frische-/Statuswerte und die Zuordnung `WS100-1943` versus `DAC1100 V2` dokumentieren.
- **Abnahme:** PASS. Acht anonymisierte GET-Fixtures anhand echter RP2040-Antworten, 12 REST-Vertragstests plus vier Einheitentests, keine Hardware-Aenderung. Siehe tests/fixtures/README.md. **Hardware noetig:** Nein.

### 2. Integration-Grundgeruest und HACS-Metadaten anlegen
- [x] `../custom_components/energy_meter_ha_fu/` mit `manifest.json`, `__init__.py`, `const.py`, `config_flow.py`, `strings.json`/Translations und sauberer Unload-Logik entwickeln.
- [x] Kompatibilitaet zu der vorhandenen HA-Installation und HACS-Repositorystruktur pruefen; noch keine automatischen HA-Neustarts.
- **Abnahme:** PASS in Offline-Stubs: HACS-Root-Struktur, Manifest, manuelle MAC-basierte Einrichtung, Uebersetzungen, Setup/Unload und 29/29 Offline-Tests. Der echte HA-Core-2026.11.3-Laufzeittest bleibt Aufgabe 9; Brands-Listing ist noch offen. Siehe ../docs/g17-ha-native-integration-scaffold.md. **Hardware noetig:** Nein.

### 3. REST-Client und DataUpdateCoordinator entwickeln
- [x] Asynchronen HTTP-Client mit Timeouts, Retry-/Backoff-Strategie, Verfuegbarkeitsstatus und klarer Trennung von Gateway und Zaehlerslots implementieren.
- [x] Die RAM-gecacheten Messwerte regelmaessig abfragen, **ohne** bei jedem Sensorabruf neue Modbus-RTU-Transaktionen auszulosen. Die Firmware nutzt nominell ~10 s Modbus-Polling; HA-Intervall abgleichen.
- **Abnahme:** PASS. Gemeinsamer Coordinator, 15s Messwertabruf, Inventar-Refresh alle vier Poll-Zyklen, Backoff 15/30/60/120 s, Wiederverbindung, keine falschen Nullwerte. 41/41 Offline-HA-Tests bestanden. Siehe ../docs/g18-ha-rest-coordinator.md. **Hardware noetig:** Nein.

### 4. Sensoren und exakte physikalische Einheiten abbilden
- [x] `measurement_schema.json` als verbindlichen Feldkatalog integrieren: V, A, W, VA, var, Hz, dimensionsloser Leistungsfaktor, kWh; passende `device_class` und `state_class`.
- [x] `stale`/`unknown` niemals als 0 darstellen; nur valide Werte als Sensorzustand verwenden. Status-/Frischeinformationen diagnostisch verfuegbar halten.
- **Abnahme:** PASS. Native Sensor-Entities mit 18 Einheiten-/Klassen-Mappings, 36 initialen Sensoren fuer vier Testgeraete, korrekter Offline/Stale-Availability, DAC-Kandidaten standardmaessig deaktiviert, negative Energiezaehler und nichtendliche Werte blockiert. 47/47 Offline-Tests bestanden. Siehe ../docs/g19-ha-sensors-units-statistics.md. **Hardware noetig:** Nein.

### 5. Dynamische Geraeteverwaltung fuer 1 bis 32 Modbus-Zaehlerslots
- [x] Ein Gateway als Hauptgeraet und jeden aktiven Slave als eigenes HA-Geraet mit dauerhaft stabilen `unique_id`-Werten (Gateway-UID + Slot/Slave + Feld) abbilden.
- [x] Hinzufuegen, Entfernen, Umbenennen, zeitweise Offline-Zustaende und wechselnde DHCP-Adresse testen. Dabei verwaiste Entities vermeiden und bestehende Nutzeranpassungen erhalten.
- **Abnahme:** PASS in Offline-Stubs: 0/1/4/32 Slaves, 288 eindeutige Test-Sensoren bei 32 WS100, dynamisches Anlegen/Deaktivieren/Entfernen, MAC/Slot-basierte IDs, parent Gateway und keine falsche Neuzuordnung alter Slave-Caches. 49/49 Tests bestanden. Echt-HA-Registry-Abnahme folgt in Aufgabe 9; Details ../docs/g20-ha-dynamic-meter-registry.md. **Hardware noetig:** Nein.

### 6. Bidirektionale Energiezaehler und Energiedashboard pruefen
- [x] Kumulierten Bezug und Einspeisung in **getrennten kWh-Entities** abbilden; `total_increasing` nur dort verwenden, wo das Zaehlerverhalten diese Klasse tatsaechlich rechtfertigt.
- [x] `DAC1100 V2`-Kandidatenwerte als **provisional** kennzeichnen und deren Energiedashboard-Freigabe bis zur echten Register-/Richtungsvalidierung unterbinden.
- **Abnahme:** Software-Gate PASS: WS100 Bezug/Einspeisung in getrennten kWh-Entities, negative Wirkleistung bleibt unabhaengiger Momentanwert, Offline/Unknown erfindet keine kWh. DAC-Kandidaten bleiben standardmaessig deaktiviert und ohne freigegebene Energiestatistik. 51/51 Offline-Tests bestanden. **Hardware-Freigabe DAC1100-V2-Richtungsregister steht separat aus und wird bewusst nicht behauptet.** Details: ../docs/g21-ha-bidirectional-energy-policy.md. **Hardware noetig:** Fuer diese Softwarepruefung Nein; DAC-Freigabe spaeter Ja.

**WS100-1 Hardware-Live-Nachweis (07.12.2026):** Negative Wirkleistung und steigender Exportzaehler bei konstantem Importzaehler wurden bestaetigt. WS100 bidirektionale Grundfunktion: PASS; DAC1100 V2 bleibt provisional und wird separat geprueft. [Messprotokoll G24](../docs/g24-ws100-1943-bidirectional-live-validation-2026-12-07.md).

**DAC1100 V2 Live-Zwischenstand (07.12.2026):** DAC-4/Slave 4 in positiver Bezugsrichtung bestaetigt (positive Leistung, import_kwh 0,000 -> 0,001). DAC-3 negative Einspeiserichtung bleibt OFFEN; kein pauschales Entfernen der HA-Provisional-Sperre. [G25 Messprotokoll](../docs/g25-dac1100-v2-positive-import-live-validation-2026-12-07.md).

**DAC1100 V2 Firmware-Richtungsfreigabe (07.12.2026):** DAC-3 Einspeisung (negative Leistung, export 0,000 -> 0,001) und DAC-4 Bezug (import 0,000 -> 0,001) funktional bestaetigt. Quell-Build 1.3.5-ota kennzeichnet nur diese drei Felder als direction_verified; Stromvorzeichen und weitere DAC-Messwerte bleiben vorlaeufig, DAC-HA-Energiedashboard bleibt gesperrt. [G26](../docs/g26-dac1100-v2-bidirectional-firmware-build-2026-12-07.md).

### 7. Automatische Erkennung vorbereiten (Zeroconf plus manueller Fallback)
- [x] HA-Config-Flow fuer Zeroconf-Discovery mit eindeutiger Gateway-Kennung und Duplikatschutz implementieren und simulieren.
- [ ] Auf RP2040-Seite mDNS/Zeroconf-Serviceankuen­digung als **separate Firmwareaufgabe** spezifizieren, danach implementieren und mit Ethernet testen. DHCP-Reservierung optional, keine feste IP voraussetzen.
- **Abnahme:** Simulierte Discovery, manuelle IP-Einrichtung und Adresswechsel funktionieren; echte Multicast-Erkennung spaeter physisch bestaetigen. **Hardware noetig:** Fuer HA-Mocks Nein; fuer echte Discovery Ja.

**Zwischenstand 2026-12-07:** HA-Zeroconf-Config-Flow und Bestaetigungsdialog implementiert und offline getestet (53/53). Firmwareseitige mDNS-Advertise-Implementierung und echter Multicast-Test **offen**. Details: ../docs/g22-ha-zeroconf-discovery.md.

### 8. GitHub Releases und signiertes Firmwareupdate integrieren
- [x] Die bestehende hostseitige GitHub-Releasepruefung (`../tools/github_release_update.py`) fuer HA als Update-Entitaet/Update-Service weiterentwickeln: stabile Releases, Versionsvergleich, Release Notes und signiertes OTA-Artefakt.
- [ ] Update ausschliesslich nach ausdruecklicher Freigabe und mit Firmware-eigener RSA-Verifikation ueber `POST /api/v1/ota`; nach Neustart `GET /api/v1/info` kontrollieren.
- **Abnahme:** Mocks fuer kein Release, neues Release, falsches Board, defekte Signatur, Downgrade, abgebrochenen Transfer und unerwartete Firmwareversion; **kein** reales Update ohne gesonderte Hardwarefreigabe. **Hardware noetig:** Fuer Mocks Nein; echtes OTA Ja.

**Zwischenstand 2026-12-07:** GitHub-Release-Erkennung, HA-Update-Entity (read-only), SHA256/Download-Host-Validierung und signierter OTA-Transportcode umgesetzt. Installationsfunktion ist absichtlich per `ALLOW_FIRMWARE_INSTALL = False` gesperrt: RP2040-Bad-Image-Recovery und Power-Cut-Tests offen; noch kein stabiles GitHub Release. **Daher bleibt der zweite Punkt bis zur realen Hardwarefreigabe offen.** 58/58 Offline-Tests bestanden. Details: ../docs/g23-ha-github-release-update-entity.md.

### 9. Integration auf vorhandenem Home Assistant kontrolliert testen
- [ ] Im **privaten** Projekt `C:\ASH\Workspace\Projects\homeassistant` vor jeder Aktion den dort dokumentierten Preflight (Ping + authentifizierte API) und Git-/Checkpoint-Status pruefen.
- [ ] Custom Integration aus dem Produktrepository fuer einen isolierten Mock-/Testaufbau bereitstellen; vorhandene KNX-/MQTT-/Energieintegrationen und Dashboards nicht veraendern. Deploy und HA-Neustart nur in einem abgesprochenen Testfenster.
- **Abnahme:** Config Flow, Geraete, Entity-Registry, Statistik und Fehlerhandling auf dem tatsaechlichen HA-Core nachgewiesen; Deploy ist ruecknehmbar. **Hardware noetig:** Nein (Mock), echte Geraete erst Aufgabe 10.

### 10. Echte Inbetriebnahme und Freigabe mit Energy Meter im Zielnetz
- [ ] Nach Anschluss am Standort: DHCP-Reservierung oder Hostname konfigurieren, mDNS-Discovery im realen LAN/VLAN pruefen, alle aktiven Modbus-Slaves/Einheiten/Frischewerte mit Hardware-Referenz vergleichen.
- [ ] Langanhaltenden Betrieb, Stromunterbrechung und kontrolliertes signiertes OTA-End-to-End inklusive Wiederverbindung und Erhalt der Konfigurationsbaenke pruefen.
- **Abnahme:** Abnahmeprotokoll mit IP-/Namenswechsel, 1-32-Slave-Verhalten, Sensorstatistiken, HA-Energiedashboard, Firmware-Update und dokumentierten offenen Punkten. **Hardware noetig:** Ja.
- **Sicherheits-Gate:** Ein gueltig signiertes, aber nicht mehr bootfaehiges Image hat weiterhin keinen nachgewiesenen automatischen Recovery-/Rollback-Weg. Vor Montage ohne USB/BOOTSEL-Servicezugang diesen Punkt inklusive Power-Cut-Tests abschliessen.

## Verbindliche Arbeitsregeln

1. **Produktcode in diesem Public Monorepo**, private Home-Assistant-Hostdaten, Tokens und Installationszustand ausschliesslich im privaten HA-Projekt bzw. Secret Store.
2. **Keine unbestaetigten Zaehlermesswerte als valide Energiezaehler** publizieren. DAC1100-V2-Register sind noch experimentell.
3. **Hardware V3/Power-MUX ist ein getrennter Hardware-Releaseprozess**, keine Voraussetzung fuer Aufgaben 1-9; nach physischer Freigabe separat importieren.
4. **Kein Firmwareupdate/Flashen oder HA-Neustart** allein durch das Abarbeiten dieser Planliste. Reale Geraeteaenderungen nur als bewusst freigegebener Test.
5. Die Home-Assistant-Integration soll spaeter **ohne feste IP** und mit stabilen Geräte-/Entitaetskennungen funktionieren; Zeroconf ist Komfortfunktion, manuelle Einrichtung bleibt verfuegbar.
6. Als Grundlage dienen `../docs/api-v1.md`, `measurement_schema.json`, `../docs/g13-open-source-github-release-updates.md` und `../docs/g14-ha-sensor-units-contract.md`.

## Bestehender Projektstand

- Raspberry Pi RP2040/W5500, API v1, bis zu 32 Slave-Slots und signiertes REST-OTA wurden im Firmwareprojekt vorbereitet bzw. getestet.
- `measurement_schema.json` erfasst die bestehenden Messwerte mit SI-Einheiten und Statistikklassen.
- Das HACS-/HA-Projekt ist im Produktrepository noch **nicht installiert**; das bisherige `examples/ota_shell_command.yaml` ist nur eine Demo fuer einen betreuten OTA-Ablauf.
- Die private HA-Installation war per API und SSH erreichbar. Der Energy Meter befindet sich noch nicht im selben Netzwerk.
- Status jeder Aufgabe wird erst nach realem Ergebnis auf `[x]` gesetzt, mit passendem Commit und Testnachweis.
