# G5 A/B-Konfiguration im Flash – V1.0.0 (2026-12-04)

## Ziel und Flashlayout

Konfigurationsspeicherung des RP2040 (16 MiB externer NOR-Flash) vor teilweise abgeschlossenen Schreibvorgaengen schuetzen. Zwei physisch getrennte 4-KiB-Sektoren:

| Bank | Offset ab Flashbeginn | XIP-Adresse | Zweck |
|---|---:|---:|---|
| A (0) | 0xFFE000 | 0x10FFE000 | abwechselnd aktuelle/letzte gueltige Konfiguration |
| B (1) | 0xFFF000 | 0x10FFF000 | abwechselnd aktuelle/letzte gueltige Konfiguration; bisheriger EEPROM-Sektor |

Das PlatformIO-Board nutzt `board_upload.maximum_size=16777216`; bei diesem Wert liegt das Linkersymbol `_EEPROM_start=0x10FFF000`. **Den Wert nicht ohne Flashlayout-Migration aendern!** Die Arduino-Pico-Toolchain verschiebt mit dem Maximum auch das Linkersymbol. Ein Versuch, den Wert auf 16769024 zu reduzieren, verschob es auf 0x10FFD000 und wurde umgehend rueckgaengig gemacht, ohne diese Verschiebung auf das Board zu flashen.

Neuer automatischer PIO-Post-Build-Guard `tools/check_flash_layout.py` bricht Builds ab, wenn das Linkersymbol nicht genau 0x10FFF000 ist oder die erzeugte BIN-Datei in die beiden reservierten Sektoren reicht. Finaler Test: `FLASH_LAYOUT PASS: binary=112376B bank0=0xFFE000 bank1=0xFFF000`.

## Transaktionsverfahren

- Vor dem Schreiben: aktuelle gueltige Bank merken und **niemals diese Bank erasen**.
- Naechste Revision in inaktiver Bank: genau den Zielsektor loeschen, Konfigurationsbytes in 256B-Pages schreiben, dabei letzte 256B-Seite fuer den Commitmarker freilassen.
- Den Inhalt aus XIP erneut auslesen, Schema/Slots, eindeutige Slave-IDs und CRC32 auf Geltigkeit pruefen und bytegenau mit den zu schreibenden Daten vergleichen.
- **Erst nach erfolgreichem Readback** im letzten 256B-Block die Commitmarkierung mit Magic, Revision, Daten-CRC und Checkwort schreiben; danach die gesamte Bank erneut validieren.
- Nur bei erfolgreichem Commit den aktiven Bankindex und die Revision im RAM umschalten; auf Fehler meldet die API fehlgeschlagen und haelt die bisherige gueltige Bank.
- Flashzugriff nur waehrend einer Benutzerkonfigurationsspeicherung, kein Flash-Schreiben bei zyklischen Messwerten. Parallel laufendes Modbus-Polling wird nur waehrend des kurzen Flashzugriffs pausiert und danach fortgesetzt.
- Wie die Arduino-Pico-EEPROM-Implementierung: IRQs sperren, ggf. Core 1 anhalten, `flash_range_erase` und `flash_range_program`, danach Core 1 und IRQs wieder freigeben. System benutzt gegenwaertig einen kooperativen CPU-Kern.
- Bootlogik: validiert beide Bänke und waehlt die gueltige Bank mit der neueren Revisionsnummer (Vergleich mit modularer 32-bit-Differenz). Bei nur einer gueltigen Bank wird diese benutzt. Bei **keiner** gueltigen Bank faellt das Programm auf die alte Schema-2-/Schema-1-Konfiguration im letzten Sektor zurueck, sofern sie noch nicht migriert/ueberschrieben wurde, ansonsten auf Werksdefaults.
- `cfg ab status` (USB) gibt Bankvaliditaet, Revisionen und aktive Bank aus.

## Reale Abnahme

1. Vor dem Update V0.9.2: Konfigschema 2, Revision 11, 4 Slaves (1,2 WS100 und 3,4 DAC1100 V2), Git clean.
2. V1.0.0: Build und UID-verifizierter Flash erfolgreich; aus Legacy-EEPROM Revision 11 geladen. `CFG_AB active=-1 bank0=INVALID bank1=INVALID running_revision=11`, die 4 Zähler blieben erhalten.
3. Ueber das native Browserformular Slot 1 zu `AB Migration Test` umbenannt: Revision 12, Bank A physisch beschrieben und gueltig, Bank B noch Legacy ohne Marker. Name wiederhergestellt: Revision 13, Bank B gueltig, beide Bänke validiert. Nach Neustart wurde B (Revision 13) ausgewaehlt.
4. Eine **temporäre, nur für diesen Test kompilierte** Fehler-Injektionsfunktion hat in der **inaktiven** Bank A den Sektor gelöscht, eine erste 256B-Datenseite geschrieben und **keinen Commitmarker** geschrieben (simulierte Stromunterbrechung). Ergebnis: `CFG_TEST_PARTIAL PASS`, A INVALID, B VALID Revision 13. Nach Reboot wurde B wie erwartet geladen und alle vier Zähler waren vorhanden.
5. Ueber das Webformular ohne Namensaenderung gespeichert, um die zweite Kopie wiederherzustellen: Bank A VALID Revision 14, Bank B VALID Revision 13.
6. **Temporäre Testfunktion und Buildflag danach entfernt**, Release V1.0.0 erneut gebaut und auf dieselbe UID verifiziert geflasht.
7. Im fertigen Release über echtes Browser-POST Testzaehler Slave 17 hinzugefügt: Revision 15 auf B; danach gelöscht: Revision 16 auf A. Finale `cfg ab status`: **active=0, bank0=VALID rev0=16, bank1=VALID rev1=15**. Die vier Originalzähler sind unverändert.
8. Finales Gerät bleibt im MASTER-Polling mit DHCP 192.168.5.200. Nach der letzten Release-Firmware im USB-Diagnosefenster: IDs 1–4 je **96 OK / 0 Timeout / 0 CRC-/Format-/Modbus-Exceptions** (insgesamt 384 erfolgreiche Transaktionen).

## Grenzen und sicherheitsrelevante Hinweise

- Es wurde eine **kontrolliert unvollständige Flash-Transaktion** simuliert, aber keine reale Versorgungstrennung im exakten Schreibmoment. Ein physischer Power-Cut-/Brownout-Test bleibt fuer eine finale Produktionsfreigabe offen.
- Das A/B-Verfahren schützt gegen eine unterbrochene Aktualisierung, solange mindestens eine Bank gueltig bleibt. Es ersetzt keine externe Sicherung, schuetzt nicht gegen beidseitige Korruption/Flashdefekt und ist keine transaktionale Speicherung anderer Firmwaredaten.
- Das EEPROM-Emulationsprogramm wird nach erfolgreicher Migration **nicht** mehr zur Speicherung genutzt. Rueckflashen sehr alter Firmware kann deshalb die modern gespeicherte Konfiguration nicht mehr korrekt interpretieren.
- Flash-Endurance erfordert spaeter Rate-Limiting, Backup/Export und ggf. Wear-Leveling fuer sehr viele haeufige Konfigurationsaenderungen.
- Die Web-Konfiguration bleibt auf ausdruecklichen Nutzerwunsch ohne USB-Freischaltcode oder Login. Daher **nur im vertrauenswürdigen lokalen Netz** betreiben, kein Portforwarding ins Internet. Gleicher Origin und Custom Header sind keine Netzwerkauthentifizierung.
- Der volle 32-Slave-Modbus-Durchsatz wurde noch nicht abgenommen: 9600 Baud und 10-s-Polling bleiben bei vielen Geraeten eine Performance-Grenze.

## DAC1100 V2 – baseline ohne zugeschaltete bekannte Last

`tools/dac_v2_load_test.py --duration 30 --interval 10`: zwei Zähler (IDs 3 und 4), insgesamt 8 CSV-Zeilen, alle Abfragen Status `ok`, Spannung 233,52–235,126 V, Strom/Leistung/Energie 0. Die Datei wurde im Git-ignorierten `tools/output/dac1100_v2_load_20261204_135427.csv` gespeichert. Dies ist **nur eine Null-Last-Baseline**, keine Validierung der Energiezählerregister, Einheit oder Richtung. Für messtechnische Freigabe definierte Last und Displayabgleich erforderlich; das Skript führt keine Elektro-Schalthandlung aus.

## Release-Nachpruefung V1.0.1
Finales Release **EM-HA-FU-1.0.1** mit korrigiertem Web-Hinweis auf A/B-Speicherung gebaut und UID-geprueft geflasht. PlatformIO-Guard PASS: BIN 112432 Bytes und beide letzten 4-KiB-Sektoren frei vom Programm. Native Chrome-Webseite, vier Messkarten, Revision 16 und laufendes Polling OK. USB: Bank 0 VALID Revision 16, Bank 1 VALID Revision 15, vier aktive Geraete. Modbus-Diagnose nach Release: ID 1/2/3 je 12 gueltige Abfragen, ID 4 elf gueltige Abfragen; insgesamt 47/47 OK, null Timeout/CRC/Modbus-Exceptions. DHCP PASS, IP 192.168.5.200, MASTER. Temporäre Flash-Fault-Injection-Funktion **nicht** im finalen Release enthalten.
