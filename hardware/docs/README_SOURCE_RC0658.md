# Energy Meter RP2040 – finaler Release-Kandidat RC0.6.58

**Dies ist das einzige aktive Projekt und der freigegebene Designstand.** Die Platine
selbst bleibt unveraendert; es gibt keine anderen aktiven Release Candidates.

## DIE ZWEI DATEIEN, DIE DU BRAUCHST

**1) Energy_Meter_RP2040_RC0.6.58_GERBER_BOHRDATEN.zip**
Nur die Herstellungsdateien: 12 KiCad-Gerber/Jobdateien (vier Kupferlagen,
Maske, Paste, Silkscreen und Umriss) + zwei Excellon-Bohrdateien (.drl)
fuer durchkontaktierte und nicht durchkontaktierte Bohrungen.
Die Dateien liegen flach im ZIP ohne verwirrende Unterordner.
Das ist die Datei, die du fuer die Leiterplatten-Herstellerpruefung verwendest.
SHA256: 0061887db01542f93f78a62dd2c38e0be7837a907c7474437cbe590a4201cab2

**2) Energy_Meter_RP2040_RC0.6.58_KOMPLETT.zip**
Alles in einem Paket, mit einem START_HIER-Dokument:
  01_Gerber_und_Drill    : alle 14 Produktionsdateien
  02_STEP_und_3D        : Leiterplatten-STEP, Baugruppen-STEP, VRML, 3D-Modelle
  03_BOM_und_PickPlace  : Stuecklisten und Bestueckungskoordinaten
  04_KiCad_Quellen      : komplette KiCad-Quelldateien als eine ZIP
  05_QA_und_Freigabe    : Pruefberichte, Bohrplaene, Hinweise/HOLDs
SHA256: 6aa69e02cf017091f14abd69b67bedbbf63df05f3b23884421b2ed2d502b9c89

## KI-CAD
Aktuelles Projekt direkt im Root: ASH_Energy_Meter_RP2040.kicad_pro
Aktuelle PCB-Datei: ASH_Energy_Meter_RP2040.kicad_pcb
PCB SHA256: 9b5d81a95021fd1fca7186fa66c07da915918114514773dc202f83695b51850a

## TECHNISCHE INTERNEN ORDNER
release_candidates/RC0_6_58_TESTPOINT_SILK_20261106 ist der originale
validierte RC0.6.58 mit komplettem historischen Fertigungspaket.
_pcbroot/ enthaelt den akzeptierten/promoteten PCBRoot-Kandidaten 000002.
qa/ sind die Qualitaetspruefungen, working/ die alte Git-Arbeitshistorie,
recovery/ enthaelt nur noch einen Hinweis auf das deduplizierte Archiv
unter _Projektintern/Recovery_Archiv_20261123/ (alle alten Dateien mit
Wiederherstellungsskript gesichert). Die KiCad-Libraries, 3dmodels/
und config/ werden vom Projekt benoetigt.
_Projektintern/ enthaelt alte Dokumente und KiCad-Autobackups; nichts
davon ist fuer den normalen Release-Download erforderlich.

**Design/Artwork: FREIGEGEBEN. Serienfertigung/Bestueckung: HOLD.**
Vor einer Bestellung benoetigen C66/C67-Y1, T1/J6-Isolation/HiPot,
Via-Tenting, SW1/SW2-Pinmap, U1/U3-Thermik sowie USB/Ethernet-Erstmuster
ihre gesonderte technische Fertigungsfreigabe. Fehlende STEP-Solids
(J4, J6, SW1, SW2, T1) sind im Modellprotokoll dokumentiert.

Erstellt/vereinheitlicht am 23.11.2026. Kein neuer Projektordner,
kein PCBRoute-Start, keine Neuberechnung des Layouts, keine Bestellung.

## CAD / STENCILAUFNAHME
CAD/Energy_Meter_RP2040_Stencilaufnahme_V2.FCStd ist das parametrische
FreeCAD-Modell der Druckaufnahme (PCB 80 x 60 x 1,6 mm, Stencil 110 x 100 mm).
Die STL- und STEP-Dateien liegen daneben. CAD/README.md beschreibt Passungen,
Druck und die einstellbaren Abmessungen. Keine PCB-Aenderung.
Aktuelle CAD-Version V2: vier parametrische D8-Eckbohrungen, alle anderen Masse unveraendert.
 
## HARDWARE-DIAGNOSE RC0.6.58
Eigenstaendiges Firmware-Projekt in Firmware_Diagnose/ mit Source, Build,
UF2, Pre-Flash-Backup und Live-Testberichten. Erster Test 04.12.2026:
RP2040 / USB / Winbond-Flash / W5500-SPI / UART1-intern / Modbus-CRC PASS.
Ethernet-Link und physischer RS485-/Modbus-End-to-End-Test noch offen.
Keine Aenderung am eingefrorenen PCB oder am separaten Energy-Meter-Projekt.


## Zwei-Platinen-Modbus-Test RC0.6.58
Eigenstaendiges Firmwareprojekt Firmware_Modbus_DualBoard/. Stand 04.12.2026:
Slave V0.2.0 auf Platine 2 (Flash-UID E462644007344333) verifiziert
geflasht und live geprueft (COM12, Rolle SLAVE, Unit 2, 1s Antwortverzug,
1Hz LED, Ethernet/W5500 aktiv). Master V0.2.0 fuer Platine 1
(Flash-UID E464401787353430) erfolgreich gebaut, noch nicht geflasht.
RS485-End-to-End-Test erst nach physischer J5-Verbindung und
Flash der Platine 1 moeglich. Verbindung: J5/1 A+ -> J5/1 A+,
J5/2 B- -> J5/2 B-, J5/3 GND -> J5/3 GND; keine +5V-Bruecke.
Anschlussdetails, DNP-Abschluss und USB-CLI: Firmware_Modbus_DualBoard/README.md.


## Hardware-Erstinbetriebnahme und universelle Diagnose-Firmware (04.12.2026)

Der **aktive, einheitliche Firmware- und Werkstattprüfstand** für die Platinenrevision RC0.6.58 befindet sich unter `Firmware_BoardTest_Unified/`. Er enthält **eine einzige UF2-Datei** für Master und Slave, USB-Laufzeitumschaltung `role master|slave|listen`, GPIO-Pinbelegung, deutsche Schritt-für-Schritt-Anleitung, automatische Platinen-Prüfberichte und einen wechselseitigen Modbus-Test. Einstieg: `Firmware_BoardTest_Unified/ANLEITUNG_DE.md`.

`Firmware_Modbus_DualBoard/` bleibt als **Archiv und Rückfallstand** mit den ursprünglichen 0.2.x-Master-/Slave-Images, Oszilloskopdaten und Reparaturnachweisen erhalten. Diese Änderung betrifft ausschließlich Firmware und Dokumentation; Gerber-/Fertigungsfreigaben bleiben unverändert.
