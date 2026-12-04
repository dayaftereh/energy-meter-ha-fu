# energy-meter-ha-fu

Integration einer bestehenden **Energy Meter RP2040**-Platine mit zwei bidirektionalen Energie-/Strommessern ueber **Modbus RTU (RS485)**. Initialisiert am 2026-12-04 auf LLO Desktop Agent.

## Projektziel
- Zwei externe bidirektionale Zaehler/Messgeraete als getrennte Modbus-RTU-Slaves erkennen, adressieren und auslesen.
- Signierte Leistungs-/Energieflusswerte erst nach Herstellerdokumentation korrekt interpretieren.
- Spaeteren Transport/Integration (z. B. Home Assistant) getrennt spezifizieren; derzeit keine Zusage zu Protokoll oder Registermapping.

## Bereits vorhandene Referenzprojekte (nicht veraendern)
- Hardware/PCB: `../energie-meter-rp2040/` (KiCad, RC0.6.58).
- Aktuelle Hardware-Werkstattfirmware: `../energie-meter-rp2040/Firmware_BoardTest_Unified/`, Anleitung `ANLEITUNG_DE.md`, Version `EM-RC0658-BOARDTEST-1.0.0`.
- Separates Firmwareprojekt: `../Energy Meter/` (enthaelt u.a. andere Anwendungen; nicht ungeprueft ueberschreiben).

## Gesicherte Platineninformationen
- Controller: RP2040.
- RS485: GP8 UART1 TX, GP9 UART1 RX, GP10 Transceiver-Richtung (HIGH sendet, LOW empfaengt).
- Stecker J5: Pin 1 A+, Pin 2 B-, Pin 3 GND, Pin 4 Schirm. Auf demselben Bus A zu A, B zu B, GND zu GND; keine +5V-Verbindung.
- R44: optionale 120-Ohm-Terminierung; R45/R46: optionale 680-Ohm-Bias-Widerstaende, laut Standard-BOM DNP. Abschluss/Bias nach kompletter Bus-Topologie pruefen.
- Werkstattfirmware: USB-CDC 115200 Baud, textbasierte Kommandos, Startzustand LISTEN (kein aktives Senden). Sie ist ein Diagnosewerkzeug, **noch kein fertig implementierter Zaehler-Master**.
- Vorbefund: Bei einer zweiten Platine wurde eine kalte Loetstelle an U5 Pin 4 (DI) dokumentiert. Nur als historische Diagnoseinformation.

## Erste Bestandsaufnahme (2026-12-04)
- Der LLO Desktop meldet gegenwaertig COM12, COM14 und COM17 als USB-Seriellgeraete (VID 2E8A); COM1 und COM3 sind andere Systemports.
- Diese COM-Nummern sind dynamisch. UID und `status`-Antwort muessen den tatsaechlich angeschlossenen Boards eindeutig zugeordnet werden. Die reine Port-Liste beweist noch keine funktionsfaehige Modbus-RTU-Kommunikation.
- Keine Geraeteadresse, Baudrate oder Register der beiden externen Zaehler bekannt; keine Modbus-Write-Befehle ausfuehren, bevor Modell, Verkabelung und Registerliste verifiziert sind.

## Naechste Schritte
1. Fotos beider Messgeraete mit Typenschild und Klemmenbezeichnungen aufnehmen; Herstellerdatenblaetter/Registertabellen und Parameter fuer Baudrate, Paritaet, Stopbits und vorhandene Slave-IDs bestimmen.
2. Aktive RP2040-USB-Konsole(n) anhand USB-ID/UID und read-only `status` pruefen. Vor einer Busabfrage verifizieren, welche Platine den Bus als Master treiben soll.
3. Bus-Topologie, Versorgung, Massebezug, Terminierung/Bias und Identitaet der Teilnehmer dokumentieren.
4. Adresskonflikt sicher aufloesen: Zwei ab Werk gleiche IDs nie parallel mit Schreibkommandos adressieren; einzelne Zaehler isoliert konfigurieren und Einstellung lesend verifizieren.
5. Lesende Modbus-Tests mit dokumentierten Registern durchfuehren, inklusive Vorzeichen, Skalierung, Wortreihenfolge, CRC, Timeouts und Fehlerbehandlung.
6. Erst danach HA-/Anwendungs-Schnittstelle und Firmware-Anpassungen planen.

## Sicherheit
Dies ist ausschliesslich Projektaufbau und passive USB-/Port-Bestandsaufnahme. Keine Firmware geflasht, keine Zaehlerparameter geschrieben, keine aktive Modbus-Busprobe. Arbeiten an netzspannungsfuehrenden Zaehlern nur spannungsfrei bzw. durch Elektrofachkraefte unter geeigneten Schutzmassnahmen.

## Live commissioning 2026-12-04 / v0.1.0
Four meters (user configured 9600 8N1): WS100-1943 IDs 1/2; DAC1100 V2 IDs 3/4. Firmware forked from unified boardtest, UART parity NONE, marker EM-HA-FU-0.1.0. Build PASS (RAM 9572, flash 62776 bytes). Picotool load/verify PASS, UID E462644007344333, COM12. FC03 address 0 count 2: ID1 01030400000000FA33; ID2 02030400000000C933; ID3 03030400005BEE628F; ID4 04030400005BED544E. All four PASS CRC, no timeout. Returned to LISTEN. Register meanings not yet verified; Ethernet DHCP no lease, link fluctuated. Original hardware and firmware repositories unchanged. Next: vendor register maps, FC04 if required, repeat polling, decode measurements. No meter settings written.
