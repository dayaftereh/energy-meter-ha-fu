# G2 Modbus-Zeitdiagnose – V0.5.0 (2026-12-04)

## Implementiert
- `src/main.cpp`: fuer jede Slave-ID 1 bis 4 kumulative RTU-Transaktionsstatistik mit `ok`, `timeout`, `crc_error`, `invalid_frame`, `exception`, empfangenen Bytes und Latenz ab TX-Ende bis erstem empfangenen Byte (Minimum/Mittel/Maximum).
- USB-Kommandos: `diag` fuer kompakte Diagnose, `diag trace on` / `diag trace off` fuer Detailausgabe je RTU-Request, `diag reset` fuer Statistikreset. Messwerte und `poll on/off` unveraendert. Keine Register-Schreibbefehle hinzugefuegt.
- RX-Zeitmarke wird beim ersten empfangenen Zeichen gesetzt. Kumulativer Mittelwert mit periodischer Begrenzung auf 4.000 Messungen, um Ueberlauf zu vermeiden. Messung ist Software-Zeitstempel und kein Logikanalysator; kleinere Jitter moeglich.
- Read-only Poller: nach Boot automatisch, vier IDs, WS100 zwei 6-Register-Bloecke + zwei Energiewerte, DAC zwei FC04-Kandidaten, 800-ms Timeout und 5-s Fehler-Backoff. Noch **ein CPU-Kern**, kein Webserver/REST/WebSocket.
- Build PASS: RAM 10.992 B, Flash 70.584 B. Zielplatine durch UID `E462644007344333` identifiziert, Flash per Picotool geladen und verifiziert (PASS).

## Ersttest auf Hardware
Nach ungefaehr 22 s automatisch gestartetem Polling, per `diag` ausgelesen:

| Slave | Typ | OK | Timeout | CRC-Fehler | Ungueltig | Modbus-Exception | Mittlere Zeit TX-Ende -> erstes RX-Byte | Min | Max |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | WS100-1943 | 18 | 6 | 0 | 0 | 0 | 37663 us | 30253 us | 46080 us |
| 2 | WS100-1943 | 12 | 7 | 0 | 0 | 0 | 37681 us | 31773 us | 47442 us |
| 3 | DAC1100 V2 | 22 | 0 | 0 | 0 | 0 | 11720 us | 10489 us | 22194 us |
| 4 | DAC1100 V2 | 21 | 0 | 0 | 0 | 0 | 12446 us | 10035 us | 26306 us |

Gesamt: 73 gueltige Antworten, 13 Timeouts, 0 CRC-/Format-/Exception-Fehler. Bei den erkannten Timeouts kamen **0 empfangene Bytes** an. WS100 haben bei Erfolg etwa 30–47 ms Antwortlatenz, DAC etwa 10–26 ms. Damit ist eine Annahme 'CRC-Schaeden durch RS485' in diesem Lauf **nicht** belegt; stummer WS100, unpassender Abstand zwischen Anfragen, Geraete-Busy, Leitung/Buszugriff oder sonstige Ursachen sind offen. Die Resultate stammen aus einem einzelnen kurzen Lauf.

## Bewertung
- Die Blockoptimierung (22 auf 12 Requests pro vollstaendiger vier-Zaehlerrunde) ist implementiert. Die WS100-Zuverlaessigkeit ist **noch nicht** abgenommen.
- 800-ms-Timeout bedeutet bei echter Nichtantwort ueber 800 ms Blockierung des kooperativen Schedulers. Nur groessere Timeouts machen das Problem nicht weg.
- Solange ein Geraet offline/stale ist, verbleibt sein letzter gueltiger RAM-Wert mit Gültigkeits-/Altersstatus, nicht als neue 0.
- DAC-Werte sind weiterhin unbestaetigte Registerkandidaten, nicht als vollstaendiger Messwerttreiber zu betrachten.
- DHCP weiterhin ohne Lease; keine LAN/API-Freigabe.

## Naechste Diagnoseschritte
1. Kontrollierter Test: gleiche Messdauer und Polling-Parameter, getrennte WS100-Abfrageabstaende (z. B. 100/250/500 ms) und wiederholte Resultate statt nicht vergleichbarer Kurztests.
2. Detallog `diag trace on` nutzen, um Fehler nach Adresse/Funktionscode/Registerblock zeitlich zuzuordnen. Kein dauerhaftes serielles Logging in produktivem Betrieb.
3. UART Empfangspfad auf RX-Overrun, DE-Abfall, Modbus 3.5-Zeichenabstand und Fremdmaster pruefen, bei Bedarf Oszilloskop/Logikanalysator an isolierter RS485-Seite.
4. Erst nach belastbarer Stabilitaet Core1/REST/WebSocket/Flash-Konfiguration fortsetzen.

## Sicherer Endzustand
Nach Test `poll off` wurde `ROLE_SET LISTEN` bestaetigt. Neustart startet Firmware-V0.5.0-Poller erneut (nur lesend). Keine Veraenderung an Zaehlereinstellungen.
