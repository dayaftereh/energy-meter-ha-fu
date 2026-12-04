# G2 Stabilitaetstest mit 10-Sekunden-Polling (2026-12-04)

## Setup
- Ziel: RP2040 UID `E462644007344333`, `EM-HA-FU-0.5.1`, USB COM12 (dynamisch), Modbus RTU 9600 8N1.
- Vier Zaehlerslaves: WS100-1943 IDs 1+2, DAC1100 V2 IDs 3+4.
- Alle 10 s pro Registergruppe; mindestens 150 ms Pause zwischen abgeschlossenen Abfragen; 800 ms Antworttimeout.
- Testskript sendete `poll on`, `diag reset`, wartete 150 s, las `diag` und `measurements` und beendete mit `poll off`. Gemessene Gesamtdauer 154,0 s. Diagnose wurde nach Start der Firmware zurueckgesetzt, Poller-Erfolgszaehler nicht.

## Ergebnis
| Teilnehmer | Poller OK seit Boot | Poller Fehler seit Boot | Diagnose OK seit Reset | Diagnose Timeouts |
|---|---:|---:|---:|---:|
| WS100 ID 1 | 77 | 0 | 58 | 0 |
| WS100 ID 2 | 76 | 0 | 60 | 0 |
| DAC ID 3 | 38 | 0 | 30 | 0 |
| DAC ID 4 | 38 | 0 | 30 | 0 |
| **Summe** | **229** | **0** | **178** | **0** |

Alle Diagnosekategorien CRC, Modbus Exception und malformed Frame = 0. Die 178 Diagnoseerfolge entsprechen dem spaeter zurueckgesetzten Diagnosefenster; es handelt sich **nicht** um 178 von 229 oder fehlende Antworten.

Antwortlatenz TX-Ende bis erstes RX-Byte:
- WS100 ID 1: Mittel 38,605 ms, Minimum 31,013 ms, Maximum 63,857 ms.
- WS100 ID 2: Mittel 38,938 ms, Minimum 31,171 ms, Maximum 53,818 ms.
- DAC ID 3: Mittel 11,144 ms, Minimum 10,033 ms, Maximum 12,164 ms.
- DAC ID 4: Mittel 11,211 ms, Minimum 10,189 ms, Maximum 12,164 ms.

Alle Cache-Werte beim Snapshot gueltig (`ok`), darunter WS100 234,960 V/234,100 V und 50,0 Hz; keine angeschlossene Last, 0 A / 0 W / 0 kWh. DAC-Spannungs-/Frequenzfelder bleiben vorlaeufige Registerkandidaten.

## Bewertung
Die vorherigen sporadischen WS100-Timeouts traten in diesem ~2,5-Minuten-Lauf nicht auf. Das langsamere Polling erscheint als belastbarer Ausgangspunkt, ist aber **kein mehrstuendiger Dauerlauf** oder Nachweis langfristiger Fehlerfreiheit. Fuer spaetere Produktfreigabe 1–24 h, Neustart, Netzwerkverlust und mindestens einen ausgefallenen Slave separat testen.

Endzustand: USB `poll off`, `ROLE_SET LISTEN` bestaetigt. Das Firmwareverhalten ist weiterhin Auto-Poll nach einem Neustart. Keine Modbus-Schreibzugriffe.
