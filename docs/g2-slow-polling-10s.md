# G2 konservatives Polling – V0.5.1, 2026-12-04

## Hintergrund
Auf Benutzerwunsch statt 1–5 Sekunden nun **10 Sekunden** Abfrageintervall für jede Registergruppe. Die zuvor diskutierten 100/250/500 ms bezogen sich auf mögliche Test-Abstände zwischen Telegrammen, nicht auf die eigentlichen Messwertintervalle. 9600 Baud allein beweist keine Busüberlastung; die vorherige Diagnose zeigte WS100-Timeouts ohne RX-Bytes.

## Umsetzung
- `src/main.cpp`: `POLL_INTERVAL_MS=10000` für alle Felder/Gruppen; `RTU_MIN_REQUEST_GAP_MS=150` Mindestabstand zwischen **vollständig abgeschlossenen** Transaktionen. Bei Fehler keine Sofort-Retry-Schleife: nächster Versuch frühestens 10 s später.
- 4 Geräte, 12 Registergruppen pro normalem Rundgang: WS100 je zwei Sechserblöcke + zwei Energiewerte; DAC1100 je zwei vorläufige FC04-Kandidaten. Periodischer RAM-Cache, Qualität `ok/stale/unknown`, USB `measurements` und `diag` bleiben erhalten.
- Unverändert: Modbus RTU 9600 8N1, 800-ms Timeout bei fehlender Antwort, keine Zähler-Schreibbefehle; Firmware bootet nach 2 s in read-only Auto-Poll.
- `EM-HA-FU-0.5.1` Build PASS (RAM 10.992 B, Flash 70.512 B); Flash+Verify PASS auf Hardware-UID `E462644007344333`.

## Live-Test
Nach ca. 36 s Laufzeit:
- ID1 WS100: 16 OK / 0 Timeout, mittlere Erstbyte-Latenz 38,210 ms.
- ID2 WS100: 16 OK / 0 Timeout, mittlere Erstbyte-Latenz 40,279 ms.
- ID3 DAC: 8 OK / 0 Timeout, 11,378 ms.
- ID4 DAC: 8 OK / 0 Timeout, 11,176 ms.
- Gesamt: **48 Transaktionen, 48 OK, 0 Fehler**. Keine CRC-/Frame-Fehler.
- Alle 22 Cache-Messwerte beim Snapshot im Zustand `ok`; ID1 234,350 V, ID2 234,250 V; DAC-Kandidaten ~234,033 V und ~234,052 V (Interpretation noch vorlaeufig).
- `poll off` wurde bestaetigt (`ROLE_SET LISTEN`); nach Neustart wuerde Auto-Poll erneut starten.

## Interpretation und weitere Tests
Der erste, kurze Test zeigt unter den langsameren Parametern eine klare Besserung gegenueber den frueheren Laeufen mit regelmaessigen WS100-Timeouts. Ursache ist **nicht** bewiesen: Busauslastung, Geraetereaktionszeit oder Gruppierung/Transaktionsabstand koennen eine Rolle spielen. Langzeittest (>1 h) und Wiederanlauf-/Fehlerausfall-Simulation fehlen. Nicht automatisch aus 48/48 auf dauerhafte Fehlerfreiheit schliessen.

Bis G3/G4 ist das weiter ein kooperativer Single-Core-Prototyp, ohne Webserver/REST/WebSocket und ohne dauerhaft konfigurierbare Namen/IDs. Ethernet hat bislang keine DHCP-Lease und zeigt fluktuierenden Link. Aktuell vorlaeufige DAC-Typinterpretation.
