# G2 Modbus-Blockoptimierung – Live-Pruefung 2026-12-04

## Ziel
Die RTU-Transaktionen fuer die beiden WS100-1943 deutlich verringern. Die neue Firmware erfasst weiterhin periodisch aus dem RAM-Cache, ohne pro Browserabfrage den Bus zu belasten.

## Implementierung
- `src/main.cpp`: `master_request` liefert bei gueltiger, zur Anfrage passender FC03/FC04-Antwort optional den gesamten Registerdatenblock zurueck; CRC, ID, Function Code und exakte Nutzdatenlaenge werden vor dem Kopieren geprueft.
- Pro WS100 nun **vier** statt neun Abfragen fuer einen kompletten schnellen+Energie-Zyklus: FC03 `0x0100`/6 Register (Spannung/Strom/Wirkleistung), `0x0106`/6 Register (Schein-/Blindleistung/Frequenz/Leistungsfaktor), `0x010E`/2 Register (Bezug), `0x0118`/2 Register (Abgabe).
- Die zehn? Nein: **acht** Sensor-Rohtelegramme pro kompletter Runde fuer beide WS100 statt achtzehn; die zwei DAC erhalten jeweils zwei weitere FC04-Abfragen. Damit insgesamt **12 statt 22** RTU-Requests pro vollstaendiger Runde aller vier Geraete, also 45,5 % weniger Anfragen.
- Die WS100-Nutzdaten umfassen 6+6+2+2=16 16-bit-Register pro Geraet. Keine Messgroesse wurde eingespart, sondern nur der Protokolloverhead. Fuer die zwei DAC bleibt ein separater FC04-Read je Kandidat, da deren Registeradressen weit auseinanderliegen. Die DAC-Registerinterpretation ist nach wie vor provisorisch.
- Cache-Felder eines Blocks werden nach gueltiger Antwort gemeinsam aktualisiert. Kein Teilupdate bei ungultiger Laenge, CRC, ungultigem Zahlenwert oder Modbus-Timeout. Die letzten Werte bleiben erhalten und werden anhand ihres Alters als stale markiert.
- Standardtimeout derzeit 800 ms, nach fehlgeschlagenem Block erneuter Versuch nach 5 s; 1-s-Frische ist daher bei Fehlern nicht garantiert. Die Firmware ist weiterhin ein **kooperativer Single-Core-Prototyp** und noch keine Core1-Entkopplung.
- V0.4.1 umfasst zwei 6-Register-Bloecke; V0.4.0 hatte einen 12er-Block fuer die ersten sieben Werte. V0.4.1 ist der aktuelle geflashte Stand.

## Live-Abnahme
- Beide Firmwarevarianten erfolgreich gebaut, auf UID `E462644007344333` mit picotool geladen, Flash-Verifikation PASS. UART 9600 8N1, kein Modbus-Schreiben.
- Manuelle Blocklaengentests per `rtu_read`: WS100 ID1 und ID2, jeweils dreimal 12, 6 und 2 Register ab `0x100`; **18/18** gueltige FC03-Antworten mit CRC PASS. Ein einmaliger manueller Test beweist noch keine Langzeitstabilitaet.
- V0.4.0 (12er-Block): nach ca. 23 s `POLL ok=61 failed=6`; bei einer spaeteren Fortsetzung kumulativ `ok=172 failed=19`. Einige WS100-Momentanwerte zeitweise stale, DAC-Kandidaten meist ok.
- V0.4.1 (zwei 6er-Bloecke): nach ca. 30 s `POLL ok=96 failed=16`. WS100 ID1 success/error 22/7, ID2 20/9, DAC ID3 27/0, ID4 27/0. Alle schnellen WS100-Werte im abschliessenden Snapshot ok (ID1 236,080 V; ID2 236,100 V; 50,0 Hz); Energieregister teils mehrere Sekunden alt, Fehler bestehen. Vergleich ist nicht statistisch kontrolliert, Tests wurden nacheinander bei wechselnden Bedingungen durchgefuehrt; kein belegter Genauigkeits-/Zuverlaessigkeitsgewinn.
- Abschliessend `poll off`, UART-Status verifiziert `ROLE=LISTEN` auf V0.4.1. Reboot startet unveraendert selbsttaetig read-only Polling.
- W5500 DHCP weiterhin ohne Lease; Link fluktuiert. Keine Web-App/APIs oder Flash-Persistenz.

## Noch offen
1. Zeitaufgeloeste RTU-Diagnose einbauen (pro Anfrage: TX-Ende, RX-Erstbyte, Byteanzahl, CRC/Exception, Overrun). Danach gleichlange, wiederholbare A/B-Tests bei identischer Buslast.
2. Externe Busmaster und elektrische RS485-Topologie/Abschluss/Bias sowie GND/Isolation pruefen; nicht ohne Messung A/B vertauschen oder auf Netzspannungsseite eingreifen.
3. Systematisch Timeout/Framegrenzen, Inter-Frame-Wartezeit und Fehlertypen untersuchen. Nicht bloss weitere Telegramme zum Kompensieren senden.
4. Scheduler-Fairness/Frische und Performance testen, dann auf Core1 auslagern und Netzwerk/Core0 mit Snapshot-Handshake implementieren.

## Code-Basis
`src/main.cpp`, `src/meter_profiles.h`; firmware `EM-HA-FU-0.4.1`; Build RAM 10812 B (4,1%), Flash 69128 B (0,4%).
