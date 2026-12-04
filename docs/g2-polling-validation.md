# G2 Polling-Scheduler – Implementierung und Live-Abnahme 2026-12-04

## Firmware
- `EM-HA-FU-0.3.0` gebaut und auf RP2040 UID `E462644007344333` geflasht, Picotool Verify PASS.
- RAM 10.812 Bytes (4,1%), Flash 68.864 Bytes (0,4%).
- Vier statisch eingetragene Geraete: WS100-1943 ID1+2 (9 Registerfelder), DAC1100 V2 ID3+4 (nur zwei vorlaeufige float32-Kandidatenfelder).
- Startet 2 s nach Boot automatisch den read-only Modbus-Poller (kein PC/Browser erforderlich).
- USB-Kommandos: `measurements` oder `poll status` fuer Snapshot; `poll off` pausiert und setzt Rolle LISTEN; `poll on` aktiviert Polling erneut. `role listen` beendet auch Polling. Nach Reboot Start wieder automatisch. Keine Konfiguration wird persistent gespeichert.
- Pro Loop maximal eine Modbus-RTU-Transaktion, Round-Robin durch 22 Felder. Bei Erfolg neu faellig nach 1/2/5 s je Feld, bei Fehler 5 s Backoff.
- RAM-Cache je Feld: double, valid, letzter Erfolg `millis()`, Folgetermin, Erfolgs-/Fehlerzaehler. Ausgabe `ok`, `stale`, `unknown`; ungueltige Werte nicht als 0 darstellen. Letzter Messwert bleibt bei Fehler erhalten.
- Modbus-Leseweg sendet FC03 fuer WS100, FC04 fuer DAC-Kandidaten, erwartet korrekte Slave-ID, Funktion, Laenge und CRC. Die bestehenden Rohbefehle bleiben fuer Diagnose.
- WICHTIG: Dies ist bewusst ein **kooperativer EIN-KERN-Prototyp**. Eine Core1-Uebernahme und gesperrte Snapshots fuer Core0 sind noch nicht implementiert. Die HTTP-Bedienung kann waehrend eines Blockier-Timeouts kurz stocken. Noch keine Web-App, REST oder WebSocket.

## Live-Messungen

### Erste Testfirmware – 250 ms Timeout
Nach Boot/ca. 8 s: 30 erfolgreiche Abfragen, 3 Fehler; alle vier Slaves im Cache sichtbar.
Nach weiterer Laufzeit (ca. 21 s): kumuliert 233 OK, 34 Fehler. WS100 ID1: 97/14, ID2: 74/20, DAC ID3: 31/0, ID4: 31/0 (Erfolge/Fehler). Mehrere WS100 Felder stale.

### Zweite Testfirmware – 800 ms Timeout (aktueller geflashter Stand)
Nach ca. 23 s: 102 OK, 14 Fehler. WS100 ID1: 44/6, ID2: 36/7, DAC ID3: 12/0, ID4: 10/1. ID2-Spannung: 0 Erfolge, 3 Fehler, Zustand unknown. Der hoehere Timeout hat keine ausreichende Verbesserung gebracht und kann die Intervalltreue sogar belasten. Es handelt sich **nicht** um einen kontrollierten A/B-Benchmark mit identischer Last/Zeitraum. Keine Zusage von 1-s-Abfrageintervallen; tatsaechliche Cache-Alter lagen bei mehreren Feldern deutlich hoeher.

Wertbeispiele V0.3 800 ms: ID1 235,780 V (stale), 50,0 Hz; ID2 50,0 Hz, Spannung unknown; ID3 Kandidat 235,476 V/50,049 Hz; ID4 Kandidat 235,505 V/50,000 Hz. DAC-Werte sind plausibel, aber nicht mit exakter Herstellerdokumentation bestaetigt.

## Befunde / weitere Arbeit
1. Wichtigen Fehlerursprung ermitteln: einzelne WS100-Felder und besonders Spannung verursachen bei regelmaessiger Abfrage Timeouts. UART-Rx-Framegrenzen, Inter-Frame-Abstand, Reaktionslatenz, Bus-Topologie und moegliche externe Teilnehmer/Busmaster pruefen, ohne irgendeine Zaehlerkonfiguration zu schreiben.
2. Register fuer WS100 gruppiert lesen (z. B. Block von 0x100 anstatt neun einzelne Requests), Antworten per Feld dekodieren, Anzahl/Intervall pro Sekunde belastbar messen. Block-Laenge nicht ohne Messung voraussetzen.
3. Poller mit festen Buszeit-Budgets, dynamischen Intervallen, Retry, Alter und kompletter Statistik absichern; Live-Status `stale` in REST und WebSocket einbauen.
4. Danach Core1 fuer RTU und Core0 fuer Netz/Web entkoppeln, Snapshot-Protokoll und Synchronisierung testen.
5. DAC1100 exakte Registermap und Energierichtung noch zu verifizieren; DAC-Kandidaten nicht als Produktionsmesswerte exponieren.
6. W5500 DHCP weiterhin ohne Lease; Link wechselte UP/DOWN.
7. Keine Flash-Konfigurations-Persistenz und noch keine konfigurierbaren Slave-IDs/Namen; dies ist spaeteres G5.

## Sicherer Endzustand
Nach abschliessendem Test `poll off` gesendet, Firmware im passiven LISTEN-Modus; bei Reboot startet sie erneut nach zwei Sekunden automatisch den Read-only-Poller. Keine Modbus-Schreibbefehle an Zaehler gesendet. Urspruengliche PCB- und Werkstattfirmwareprojekte nicht geaendert.
