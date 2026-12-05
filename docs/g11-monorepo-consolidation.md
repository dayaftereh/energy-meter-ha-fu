# G11 – Gemeinsames Produktrepository: Firmware + Hardware RC0.6.58 + Home Assistant

**Datum:** 2026-12-05
**Quelle:** LLO Desktop Agent, `C:\ASH\Workspace\Projects\energie-meter-rp2040` (bestehendes KiCad-Projekt, nur **gelesen/kopiert**, nicht verschoben oder verändert).
**Ziel:** `C:\ASH\Workspace\Projects\energy-meter-ha-fu` (Git, Branch `feature/ota-lab` zum Zeitpunkt des Umbaus).

## Verzeichnisstruktur

- `firmware/`: Eigenständiges PlatformIO-Projekt mit `platformio.ini` (stabiler, USB-fähiger Build), `platformio_ota_lab.ini` (signierter REST-OTA-Labor-Build), `src/`, `lib/`, `web/`, `tools/`.
- `hardware/kicad/`: Haupt-KiCad-Schaltpläne, PCB, Libraries, 3D-Package-Footprints, `manufacturing/` mit den zwei autoritativen RC0.6.58-ZIP-Archiven, bestehender SHA256-Dateimanifest.
- `hardware/cad/`: parametrisierte **FreeCAD**-Stencilaufnahme V1/V2, dazu STEP und STL sowie Quellskripte/Prüfprotokolle aus dem ursprünglichen `CAD/`.
- `hardware/releases/RC0.6.58/`: gezielt extrahierte, direkt nutzbare STEP-Baugruppe, 4L-Blank-PCB-STEP, BOMs, Bestückungsdaten und wichtige Fertigungs-/QA-Berichte **aus dem unveränderten vollständigen ZIP**, mit SHA256-/Größen-Manifest.
- `hardware/docs/`: originaler Hardware-Projekt-README, Release-Index, Design-Freeze, Release-Candidate-Metadaten und **NOT_FOR_PRODUCTION_HOLD**.
- `home-assistant/`: reservierter Platz für eine künftige HACS-kompatible native Integration und Tests; bisher nur **Konzept/Beispiel**, noch keine produktive Integration.
- `releases/`: signierte Test-OTA-Datei und USB-Bootstrap-Firmware sowie stabiler V1.2.3-Release.
- `docs/`: gemeinsame API-, Hardware-/Firmware-/OTA-Abnahmeprotokolle.
- `examples/`: bisheriger Home-Assistant-Shell-Command als historisches Beispiel.

## Fertigungspaket – wichtiger Status

Die Original-Hardware-README des Ausgangsprojekts beschreibt RC0.6.58 ausdrücklich als **finalen Design-Release-Kandidaten**, nicht als freigegebene Serienfertigung. In `NOT_FOR_PRODUCTION_HOLD.txt` stehen offene Prüfungen: C66/C67 Y1-Kondensatoren, T1/J6 Isolation/HiPot, Via-Tenting, SW1/SW2 Kontaktbelegung, Thermik, USB/Ethernet-Erstmuster und erforderlichenfalls kontrollierte Impedanz. Daher **keine GoFab-/Produktionsfreigabe durch den Monorepo-Import**. Es wurden weder Gerberdaten noch das PCB neu generiert.

Die beiden Quellarchive `hardware/kicad/manufacturing/Energy_Meter_RP2040_RC0.6.58_GERBER_BOHRDATEN.zip` und `Energy_Meter_RP2040_RC0.6.58_KOMPLETT.zip` sind identisch mit dem bereits übernommenen Hardware-Snapshot. Die zweite ZIP enthält zusätzlich eine große VRML-Baugruppenvisualisierung (~16 MiB entpackt), die bewusst **nur im vollständigen ZIP** verbleibt, um redundante Binärdaten zu vermeiden. Die beiden wesentlichen STEP-Modelle sind extrahiert.

## Build- und Testanleitung nach der Ordnerumstellung

Das Arbeitsverzeichnis ist jetzt `firmware/`, nicht mehr das Repository-Root.

~~~powershell
cd firmware
python tools/embed_web.py
python tools/embed_docs.py
python -m platformio run
python -m platformio run -c platformio_ota_lab.ini
python tools/test_ota_lab.py
~~~

Die OTA-RSA-Schlüssel befinden sich **außerhalb** des Repositories auf dem LLO Desktop Agent. Das generierte öffentliche Schlüsselmaterial bleibt in `firmware/src/ota_public_key.h`. Signieren und Hochladen:

~~~powershell
cd firmware
powershell -ExecutionPolicy Bypass -File tools/ota_sign.ps1 -Binary .pio/build/ota_lab/firmware.bin -Output .pio/build/ota_lab/firmware.ota
python tools/ota_upload.py --url http://DEVICE-IP --expect-version EM-HA-FU-1.3.4-ota .pio/build/ota_lab/firmware.ota
~~~

Das bestehende Gerät läuft nach realen REST-OTA-Tests mit V1.3.4-ota, vier erhaltenen Zählern und Konfigurationsrevision 23. Dieser **Repository-Umbau flasht ausdrücklich keine neue Firmware** und verändert die USB-Installation nicht.

## Prüfnachweise der Übernahme

- Original `CAD/` → `hardware/cad/`: **17/17 Dateien** nach SHA256 identisch.
- 13 aus dem autoritativen Komplett-ZIP extrahierte Fertigungs-/3D-/QA-Dateien, einzeln gehasht: **13/13 SHA256 PASS**.
- Erhaltener KiCad-Snapshot bereits zuvor mit SHA256-Manifest gesichert, u. a. alle fünf Schaltplan-Unterseiten und das PCB.
- Firmware nach Verschieben der Source-, Lib-, Tool- und Webverzeichnisse: **normaler PlatformIO-Build PASS**, **OTA-PlatformIO-Build PASS**, FS-/Config-A/B-Overlap-Guard PASS.
- Die alte `v1.2.3`-Git-Markierung bleibt historisch erhalten; durch den Umbau wird kein bereits ausgerolltes Firmware-Binary nachträglich verändert.

## Ausgrenzungen aus dem Produktrepository

Kein vollständiger Import von `working/`, `qa/` (~57 MiB), `_pcbroot/`, `_Projektintern/` (mit ~128-MiB Recovery-Archiv) oder alten `recovery/`- und Firmware-Diagnoseexperimenten. Diese sind historische Entwicklungs-/Backupdateien des separaten Quellprojekts, keine aktiv freizugebenden Produktbestandteile; sie bleiben im ursprünglichen Projekt erhalten. Sollten sie später für einen bestimmten Test benötigt werden, werden die nötigen Dateien gezielt übernommen und referenziert.

## Nächster Abschnitt: Home Assistant

Der Nutzer beschreibt die konkret vorhandene Home-Assistant-Umgebung im folgenden Arbeitsschritt. Bis dahin wird **keine Installation durchgeführt** und keine unbestätigte Integration/Autodiscovery erfunden. Vorgesehen sind lokale REST-Messwerte, Verfügbarkeits- und Aktualisierungsstatus, Zuordnung der bis zu 32 Modbus-Zähler sowie ein Wartungs-/Update-Entity für bereits signierte OTA-Pakete. Negative Einspeisungs-/Exportdaten und DAC-V2-Kandidatenregister bleiben bis zur Messvalidierung ausdrücklich vorläufig.

## Offene technische Sicherheitsgates

Das REST-OTA ist mehrfach tatsächlich auf dem RP2040 getestet. Ein **gültig signiertes, aber nicht mehr bootfähiges Image** hat noch keinen getesteten automatischen A/B-Firmware-Rollback; physische Power-Cut-Tests während der Installation fehlen. Vor dauerhafter Montage ohne USB/BOOTSEL-Servicezugang muss dies nachgeholt oder ein anderer Rettungsweg geschaffen werden.

## Ergaenzung: Hardware-Bauteildatenbank und Leiterplatten-Designregeln
Zusätzlich wurden die 14 Quelldateien unter `ComponentDatabase/` (projektspezifische Symbol-/Footprint-/VRML-Bauteile und ein Datenblatt) unverändert nach `hardware/component-database/` übernommen. Die drei bestehenden JSON-Konfigurationsdaten zu GND-Ausnahmen und JLCPCB-Lagenaufbauten/kontrollierter Impedanz liegen unter `hardware/config/`. SHA256-Vergleich Quelle/Ziel: **17/17 Dateien PASS**. Diese Materialien wurden nicht bearbeitet und sind keine neue Freigabe für Bestückung oder Fertigung.
