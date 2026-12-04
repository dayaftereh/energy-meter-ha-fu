# G8 – Erster Live-Lastversuch und Release-Checkpoint

Datum: 2026-12-04 · Projekt: energy-meter-ha-fu · LLO Desktop Agent

## Ausgangslage

Der Benutzer hat erstmals ein kleines Netzteil am Zähler mit Modbus-Slave-ID 1 (WS100-1, WS100-1943) angeschlossen. Die elektrischen Anschlussarbeiten wurden **nicht** vom Agenten durchgeführt. Ein Lasttest für die DAC1100-V2-Zähler bleibt ausdrücklich zurückgestellt.

Ziel dieser Session: den vorhandenen Live-Stand bestätigen, die bisherige Dokumentation überprüfen, Änderungen dokumentieren und den stabilen Softwarestand ohne neue Firmwareänderungen committen.

## Snapshot der tatsächlichen RP2040-Web-API

Live per Browser des LLO Desktop Agent vom nativen W5500-Gateway `http://192.168.5.200/` ausgelesen, nicht von einer USB-Vorschau:

- `GET /api/v1/info`: `EM-HA-FU-1.2.3`, `polling=true`, IP `192.168.5.200`, Uptime beim Sample ca. 852,6 Sekunden.
- `GET /api/v1/network`: `mode=dhcp`, `connected=true`, `dhcp_ok=true`, `link=up`, MAC `02:40:07:34:43:33`, Maske `255.255.248.0`, Gateway `192.168.2.1`, DNS `192.168.3.11`, `led_mode=HEALTHY`.
- `GET /api/v1/config`: `schema_version=3`, `revision=23`, vier aktive Geräte, insgesamt 32 Slots. Slaves: WS100-1 (1), WS100-2 (2), DAC-3 (3), DAC-4 (4). Beide DACs sind `dac1100_v2_candidate`.
- `GET /api/v1/measurements` lieferte gültige, frische Messfelder für alle vier Zähler.

### WS100-1, Slave-ID 1 – Netzteil angeschlossen

| Feld | Live-Wert | Status |
| --- | ---: | --- |
| `voltage_v` | 237,94 V | ok |
| `current_a` | 0,111 A | ok |
| `active_power_w` | **9 W** | ok |
| `apparent_power_va` | 26 VA | ok |
| `reactive_power_var` | −20 var | ok |
| `power_factor` | 0,34 | ok |
| `frequency_hz` | 50 Hz | ok |
| `energy_import_kwh` | 0 kWh | ok |
| `energy_export_kwh` | 0 kWh | ok |

Die Werte sind eine einzelne Live-Momentaufnahme und keine messtechnische Kalibrierung. Insbesondere `0 kWh` in einem Moment bedeutet nicht, dass der tatsächliche Energiezähler über längere Zeit keinen Verbrauch erfasst. Der Leistungsfaktor <1 ist bei einem kleinen elektronischen Netzteil plausibel, ohne dass daraus eine Messgenauigkeitsaussage folgt.

### Übrige Zähler im selben Snapshot

- Slave 2 WS100: 237,84 V, 0 A, 0 W, 50 Hz, Status ok.
- Slave 3 DAC1100 V2: 237,912 V, Frequenz-Kandidat 50 Hz, sonstige Leistungs-/Stromkandidaten null. Werte weiterhin *provisional*, kein Lasttest.
- Slave 4 DAC1100 V2: 237,629 V, Frequenz-Kandidat 50 Hz, sonstige Leistungs-/Stromkandidaten null. Werte weiterhin *provisional*, kein Lasttest.

## Software und Bedienung – bestätigter Release V1.2.3

- Web-HMI mit Tabs **Messwerte**, **Geräteverwaltung**, **API & Dokumentation**; Deutsch/Englisch, Statusanzeige, eigene Löschbestätigung und Aktionsicons.
- Geräteverwaltung bis 32 konfigurierbare Slots, eindeutige Slave-IDs 1–247, Namen und Gerätetypen im lokalen Netzwerk bearbeitbar; Speichern und Löschen ohne USB-Code.
- Netzwerkverwaltung mit **DHCP oder statischer IPv4**, Maske, Gateway, DNS und schreibgeschützter MAC-Adresse. Notfall-Rücksetzen auf DHCP über USB-Konsolenbefehl `net dhcp reset`; Benutzer wünscht gegebenenfalls künftig einen zusätzlichen Button. Für einen solchen Button müssen sichere Auslösung und Verfügbarkeit bei unerreichbarer IP sorgfältig geklärt werden (ein rein webbasierter Button hilft nicht, wenn das Netz bereits unerreichbar ist).
- Konfiguration in zwei getrennten 4-KiB-Flashbänken mit CRC/Commitmarker, Schema 3, Revision 23. Ein kontrolliert unterbrochener Schreibvorgang wurde zuvor simuliert und Wiederherstellung bestätigt; *physischer Power-Cut-Test bleibt offen*.
- Active-low Error-LED D26/GP19: HEALTHY kurzer Puls, Netzwerkproblem Doppelblitz, RTU-Fehler Dreifachblitz, bei längerem Ausfall schnelle Folge. Aktuell HEALTHY. Optische Pulsvermssung nicht erfolgt.
- `docs/api-v1.md` wird über `GET /api/v1/docs.md` als Markdown bereitgestellt und in der HMI gerendert. REST-V1-Endpunkte für Info, Zähler, Messwerte, Konfiguration und Netzwerkeinstellungen.
- Die gelegentlichen DHCP-Fehlversuche beim Boot haben einen automatischen Retry; das gelegentliche vorübergehende 0-Byte-RTU-Verhalten beim Start wurde beobachtet und hatte sich zuletzt erholt. Ursachen noch nicht abschließend untersucht.

## Checkpoint und nächster Arbeitsabschnitt

**Release-Baseline:** EM-HA-FU-1.2.3, Vorgänger-Commit `84edc04`; Firmware wird in dieser Dokumentationssession weder geändert noch erneut geflasht. 

**Offen, bewusst nicht als fertig deklariert:**
1. Startzuverlässigkeit von DHCP und Modbus in längeren Boot-/Netzwerklasttests untersuchen.
2. Error-LED an der Hardware optisch prüfen.
3. Notfall-Netzwerkreset über USB beibehalten; optional Reset-Button nur mit klarer Bedien- und Sicherheitslogik entwickeln.
4. Home Assistant / WebSocket später ergänzen.
5. DAC1100-V2-Lastvalidierung erst zu einem späteren Zeitpunkt nach Benutzerwunsch.

## Reproduzierbarkeit

Projektpfad `C:\ASH\Workspace\Projects\energy-meter-ha-fu`.

API: `http://192.168.5.200/api/v1/measurements`, `/api/v1/network`, `/api/v1/config`. Die IP ist über DHCP bezogen und kann künftig wechseln.

Keine Änderung an der angeschlossenen elektrischen Last, keine Modbus-Register-Schreiboperation, keine Firmware-Flashaktion in diesem Dokumentationsdurchlauf.
