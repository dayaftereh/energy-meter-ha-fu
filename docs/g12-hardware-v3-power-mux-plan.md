# G12 – Hardware V3 Power-MUX: Ausblick, kein aktiver Hardware-Import

**Geprüft:** 2026-12-05 auf LLO Desktop Agent.  
**Aktives Hardware-Engineering-Quellprojekt:** `C:\ASH\Workspace\Projects\energie-meter-rp2040`  
**Gemeinsames Produkt-Monorepo:** `C:\ASH\Workspace\Projects\energy-meter-ha-fu`

## Geprüfter Quellstand

Das separate Hardwareprojekt enthält `Firmware_BoardTest_Unified/`. Das dortige `release_manifest.json` dokumentiert:
- **Test-Firmware:** `EM-RC0658-BOARDTEST-1.0.0`
- **UF2-Artefakt:** `Firmware_BoardTest_Unified/artifacts/EM_RC0658_BOARDTEST_1.0.0_UNIFIED.uf2`
- **Board-Revision:** `RC0.6.58` (derzeitiges Hardwareprodukt)
- **SHA256 laut ursprünglichem Release-Manifest:** `6f51667852301d82716ff862142e6b15f44c3d41732733984077e509c79eb169`
- **Standard nach Power-Cycle:** `LISTEN` (passiv), Master/Slave-Auswahl über USB CDC 115200 baud, nicht persistent.
- **Prüfumfang:** RP2040, RAM, JEDEC-/Flash-Diagnose, W5500/Ethernet, UART1, Modbus RTU FC03/diagnostischer Echo-Frame, RS485, Status-LED.
- **Grenzen:** Keine automatische Messung von analogem Ripple, Bordstromaufnahme, 24h-Dauerlauf oder realer Kontaktqualität, Isolation/HiPot und sämtlicher mechanischer Prüfungen.

Ein vorhandenes Log `Firmware_BoardTest_Unified/logs/boardtest_20261204T090934Z.json` zeigt erfolgreich ausgeführte FC03- und Echo-Transaktionen in der geprüften Richtung, mit `errors=[]`. Das ist ein **Testnachweis für RC0.6.58**, kein bereits erfolgter V3-Test.

Bei der Prüfung wurden noch **keine als V3/Power-MUX gekennzeichneten Release-Dateien** im maßgeblichen Hardware-Quellprojekt gefunden. Die V3-Entwicklung ist für später angekündigt, nicht abgeschlossen oder freigegeben.

## Gewünschte V3-Hardwareänderung

Die spätere V3 soll die Auswahl/Verwendung von **USB-VBUS und externer 5-V-Versorgung** hardwareseitig vereinfachen, idealerweise ohne umfangreiches manuelles Umlöten. Die konkrete Schaltungsimplementierung (Power-MUX/ORing, Rückspeiseschutz, Priorität, Spannungsabfall) wird im Hardwareprojekt ausgelegt und anhand des tatsächlichen Anschlussplans und Messprotokolls beurteilt. Diese Notiz behauptet **keine** bereits festgelegte Bauteilauswahl oder erfolgreiche V3-Hardwaremessung.

## Versions- und Verantwortungsgrenze

1. **Hardwareversion getrennt von Softwareversion halten.** Der vorhandene Hardware-Release bleibt RC0.6.58; die geplante V3 bekommt erst nach ihrem Engineering-/QA-Gate eine eindeutige eigene Hardware-Revision bzw. Releasekennung. Keine pauschale Umbenennung von RC0.6.58 in V3.
2. **Bestehende Energy-Meter-Firmware bleibt unverändert.** Die echte RP2040-Platine läuft als Testsystem unter `EM-HA-FU-1.3.4-ota`. Der Power-MUX ist eine Versorgungsschaltungsänderung. Änderungen an Pinout, Einschaltverhalten, VBUS-Sense (GPIO24), Boot-/Power-Sequenz oder Pegeln müssen vor der Aussage `Firmware unverändert kompatibel` nachgemessen werden.
3. **Home Assistant bleibt vorerst unverändert.** Gleiche REST-API/Modbus-Slaves/OTA-Funktion, sofern keine Schnittstellen-/Funktionalitätsänderung notwendig wird.
4. **Testfirmware ist separat.** Das Unified BoardTest UF2 ist eine Abnahme-/Diagnose-Firmware mit LISTEN-Default und USB-Kommandos; nicht mit dem produktiven Energy-Meter- und OTA-Image verwechseln.

## Voraussetzungen, bevor V3 ins Monorepo übernommen wird

- Engineering-KiCad-Schematic/PCB komplett, ERC/DRC bestanden und belegter Versions-/Änderungsbericht.
- Power-MUX durchmessen für USB **allein**, externe 5 V **allein**, **beide** Quellen gleichzeitig sowie Umschalten, Trennen und Wiederverbinden; Rückspeisung in USB-Host oder externen Eingang nach Datenblättern verhindern.
- Versorgungsspannung, Ripple/Transienten, Stromaufnahme, thermische Last, Brownout und reproduzierbarer RP2040-Reset/Boot messen.
- USB-Erkennung `VBUS_SENSE` sowie USB-CDC/BOOTSEL, Ethernet/W5500 und RS485-Modbus für jeden Versorgungsmodus prüfen.
- Unified BoardTest auf physischer V3 ausführen; vorhandene Modbus-RTU-/W5500- und Hardware-QA-Checks ergänzen.
- Vorhandene Firmware gegen V3 testen ohne stillschweigende Firmwareänderung; OTA-Konfigurationsbank-Erhalt sowie signierter REST-Updatepfad soweit möglich erneut nachprüfen.
- Separate Produktions-/Sicherheitsfreigabe prüfen (bisheriger RC0.6.58-Release ist **NOT_FOR_PRODUCTION_HOLD**). Keine V3-Fertigung aus einer nicht freigegebenen Testversion.
- Danach die **finalen** V3-Schaltpläne, PCB, Libraries, BOM, Gerber/Drill, 3D-STEP, Testlogs und Release-Manifest mit SHA256 in `hardware/releases/<freigegebene-revision>/` und `hardware/kicad/` als neue revisionierte Quelle übernehmen. Vorhandene RC0.6.58-Unterlagen bleiben archiviert, reproduzierbar.

## Status

**Nur Vorbereitungs-/Abgrenzungsvermerk.** Es wurden keine V3-Dateien importiert, keine Produkt-Firmware verändert, keine Platine geflasht und keine Home-Assistant-Dateien angepasst.
