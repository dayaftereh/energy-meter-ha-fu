# Energy Meter RP2040 – RC0.6.58 Release Candidate, 06.11.2026

**Technisches Preproduction Review-Paket erstellt / KiCad QA bestanden / Hersteller- und Erstmusterfreigaben weiterhin HOLD.**

PCB SHA256: 9b5d81a95021fd1fca7186fa66c07da915918114514773dc202f83695b51850a. PCBRoute-Historie: energy-meter-rp2040, Kandidat 000002 promoted; nach finaler RC58-Freigabe aus dem gemeinsamen Router-Speicher entladen und abgemeldet, Projektquellen erhalten.

Geaendert: ausschliesslich F.SilkS D+ und D- an D6 Pin1/Pin3, GND an TP8, 3V3 an TP11, ETH 3V3A an TP9 sowie BOOTSEL (SW1) und RUN (SW2) einheitlich oberhalb der Taster.
Keine neuen Testpads, keine Netzliste/Copper/Bauteilverschiebung; Testpunkte existieren bereits im Layout.

Paketordner: RELEASE_PACKAGE_RC0658_PREPROD_20261106
Vollstaendiges Review-Paket: RC0658_COMPLETE_PREPRODUCTION_REVIEW_ONLY.zip (SHA256 edc9de8f66f1fb4d430f904ede2fe9ab268569299487580237a0e3668fb91381).
Gerber & Excellon: RC0658_GERBER_EXCELLON_REVIEW_ONLY.zip (SHA256 e6fbff2add5c51ea4c3a5648b09780ed54ce8887379f148e98971e84021353e4).
STEP: Bare PCB 4L und Solids-verfuegbare Baugruppe (fehlende J4/J6/SW1/SW2/T1 STEP Solids) plus vollständige VRML Mesh Szene. Modelle mech. identisch RC57 und im QA-Metadatenblatt mit Checksums dokumentiert.
BOM: 124 KiCad Referenzen, 110 bestueckbare Ref; R54/R55 82 Ohm LCSC C137676. PnP Front 103, Back 0, manueller THT Rest.
Full CAD source: Source/RC0658_CURRENT_KICAD_SOURCE.zip mit PCB, Schaltplaenen, Bibliotheken und KiCad Projektdateien.

QA: native DRC0/ERC0/Parity0/Opens0, PCBRoot Kandidat 000002 validiert/akzeptiert/promotet.
Gerber-Normalvergleich: nur F.SilkS Plotgeometrie anders, andere 10 Gerber-Plotlagen und PTH/NPTH identisch.
Quality/RC0658_LAYER_GEOMETRY_QA.json und Quality/RC0658_INDEPENDENT_SILK_ONLY_DIFF.json.

**HOLD, keine Fertigung/Bestellung:** C66/C67 Y1, T1/J6 Isolation, Via Tent, SW1/SW2 physical mapping, U1/U3 thermals, first-article USB+Ethernet, ggf. TDR. Offene Liste in Quality/RC0658_FAB_PCBA_REVIEW_CHECKLIST.json.

**Final Design-Freeze 06.11.2026:** Nutzer hat Silkscreen visuell freigegeben, Paket SHA verifiziert und Kopien in LLO Downloads hinterlegt. PCBRoute-ID aus dem gemeinsamen Service entfernt. Hersteller-/Erstmusterfreigaben weiterhin HOLD. Einzelheiten: FINAL_DESIGN_FREEZE_20261106.md.

**Projekt-Cleanup 23.11.2026:** Alte RC0.6.49 bis RC0.6.57, altes PCBRoot-Archiv und veraltetes RC0.6.40-Bundle sind geloescht. Das aktuelle RC0.6.58-Paket und seine SHA256-Pruefsummen blieben unveraendert. Nachweis unter qa/FINAL_CLEANUP_DELETED_OBSOLETE_20261123.json.
