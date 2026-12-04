# G9 – RP2040/W5500 OTA-Labor (noch NICHT installationsreif)

**Datum:** 2026-12-05  
**Branch:** `feature/ota-lab`; bestehender stabiler Release-Tag `v1.2.3` auf `main` bleibt unverändert.  
**Ziel:** Firmware über LAN/Home Assistant aktualisieren können, ohne später im Zählerschrank an USB zu müssen.

## Ergebnis bisheriger Tests

| Test | Ergebnis |
| --- | --- |
| Arduino-Pico-Core bringt native `Updater`/`PicoOTA` samt OTA-Bootloader mit | Auf LLO Desktop Agent in installierter Core-Version gefunden |
| Bestehende Firmware kompiliert regulär | PASS, unveränderte Konfigurations-Flash-Adressen |
| Initiales OTA-Labor mit 2 MB LittleFS und normaler 16-MB-Adressierung | **UNSICHER**: FS bis `0x10FFF000` überdeckte bestehende Konfigurationsbank `0x10FFE000` |
| Schutz durch OTA-Labor-Partitionierung | PASS, siehe Layout unten |
| `Updater.begin`, `Updater.writeStream`, `Updater.end` gegen installierten Core kompiliert | PASS (Compile-/Link-Probe, niemals zur Laufzeit aufgerufen) |
| Signierter Firmware-Upload übers Netzwerk | NOCH NICHT implementiert |
| Gültiges OTA-Image gegen SHA256-/Board-/Format-/Längenmanifest offline geprüft | PASS |
| Negativtests (falsches Board, UF2, manipulierte SHA, fehlende Version, zu kurze Datei) | PASS: zusammen 7/7 |
| Bootloader installiert und OTA-E2E über W5500 durchgeführt | **NEIN, AUS SICHERHEIT NICHT GEFLASHT** |
| Verbindungsabbruch/Stromausfall beim OTA-Upload und während Bootloader-Kopieren | Noch kein Hardwaretest |
| Automatisches Rollback bei nicht mehr startfähiger Anwendung | **Nicht durch Standard-OTA nachgewiesen** |

## Flash-Partitionierung: wesentlicher Befund

**Stabiles V1.2.3:** Flash ist physisch 16 MiB. Bestehende Flashbanken (je 4 KiB) liegen fest bei Offset `0xFFE000` (Bank A) und `0xFFF000` (Bank B). Die normale Core-FS-Partition endet direkt vor dem letzten EEPROM-Sektor `0xFFF000`; das **würde Bank A überschreiben**. FS einfach im bisherigen Release einschalten ist verboten.

**Isoliertes `platformio_ota_lab.ini`:** Wir melden dem Arduino-Core bewusst 8 KiB weniger Flash, als der Chip physisch besitzt: `board_upload.maximum_size=16769024` (nur Laborumgebung!). Das Framework reserviert zusätzlich einen 4-KiB-EEPROM-Sektor, dadurch entsteht dieses Layout:

| Physischer Flashbereich (XIP) | Verwendung im OTA-Labor |
| --- | --- |
| `0x10000000` … vor `0x10DFD000` | OTA-Bootloader + Firmware (coreverwaltet) |
| `0x10DFD000` … `0x10FFD000` | 2-MiB-LittleFS für temporäres OTA-Binary |
| `0x10FFD000` … `0x10FFE000` | vom Framework reserviertes 4-KiB-EEPROM (nicht von der Firmware benutzen) |
| `0x10FFE000` … `0x10FFF000` | unveränderte A/B-Konfigurationsbank 0 |
| `0x10FFF000` … `0x11000000` | unveränderte A/B-Konfigurationsbank 1 |

Das OTA-Labor verwendet **ausschließlich über `ENERGY_METER_OTA_LAB` bedingten Code**, der diese **bestehenden** Konfigurationsbankadressen beibehält und den geänderten Linkerwert kontrolliert. Der Post-Build-Guard `tools/check_flash_layout.py` prüft im OTA-Labor explizit `_FS_start`, `_FS_end`, `_EEPROM_start` sowie Anwendungsgröße und verweigert eine Überlappung. Das normale `platformio.ini` bleibt auf dem ursprünglichen 16-MiB-Layout.

**Labor-Build vom Testlauf:** `OTA_LAB_LAYOUT PASS`, `FLASH_LAYOUT PASS`, binäre Größe ca. 169 KiB, FS 2 MiB. Das ist ein **Layout-/Kompilierungstest**, kein Nachweis der korrekten Laufzeitfunktion von LittleFS oder Bootloader.

## Warum noch nicht flashen?

Der RP2040 hat ohne zusätzliche Hardware keinen Ethernet-ROM-Recovery-Modus. Fällt die laufende Anwendung so aus, dass auch Ethernet nicht startet, hilft weder ein Home Assistant Update noch ein Netzwerk-Reset. Die Standard-OTA-Routine ist laut Arduino-Pico-Dokumentation gegen abgebrochene **Flash-Kopiervorgänge** ausgelegt, garantiert aber kein automatisches Downgrade, wenn eine *formal gültige, aber defekte* Firmware nachher nicht startet. Genau dieses Szenario ist im Zählerschrank besonders kritisch.

Außerdem hat die aktuelle HMI/REST-API noch **keine authentifizierte OTA-Upload-Strecke**: Die normalen lokalen Konfigurationsbefehle ohne Anmeldung dürfen keinesfalls als Schutz für einen Firmware-Flasher genügen. Die `*.bin.signed`-Dateiendung allein ist **kein Beweis einer gültigen Signatur**.

## Sicherheitsanforderungen vor einem produktiven OTA-Release

1. **Schlüssel & Vertrauensanker:** RSA-2048/SHA256-Signatur oder vergleichbar. Öffentlichen Prüfschlüssel fest in der Firmware, privaten Schlüssel ausschließlich außerhalb des Git-Repositories verwahren. Ohne gültige Signatur keine Aktivierung.
2. **LAN-Transport:** eigener Upload- oder Pull-Endpunkt für W5500, begrenzte gleichzeitige Verbindungen, Rate/Size-Limits, maximal 2-MiB-Staging, explizite Zustimmung; nicht über den bisherigen Config-POST. Home Assistant darf Update triggern, aber keine unsignierte Firmware aufspielen.
3. **Flash-/RTU-Sicherheit:** vor Update Schreibsperre der Zählerkonfiguration, Bus-Operationen ordnungsgemäß pausieren, keine parallelen Flashoperationen der zwei CPU-Kerne, Transaktion im Filesystem schließen.
4. **Update-Integrität:** Board-Typ, Hardware-Revision, Zielversion und SHA256 plus kryptographische Signatur prüfen, dann erst Bootloader-Update beauftragen.
5. **Bootprüfung & Recovery:** Neustart, Netzwerk/IP/MAC, 4 Geräte und Konfigurationsrevision, Modbus-Scheduler und REST-API innerhalb definierten Zeitfensters prüfen. Beim ausgefallenen Netzwerk darf der Boot nicht dauerhaft unzugänglich werden. Für echten automatischen Firmware-Rollback ggf. eigenen sekundären Bootslot/Recovery-Bootloader entwickeln; Standard-PicoOTA allein erfüllt diese Anforderung **noch nicht**.
6. **Hardwaretests VOR Einbau:** USB-Rettungsmöglichkeit muss während Entwicklung vorhanden bleiben. Beschädigtes Image, falsche Signatur, LAN-Kabel entfernen, unvollständiger Upload, Stromausfall zu mehreren Zeitpunkten, absichtlich defektes Image und Wiederherstellung ausführen.
7. **Transport-/Home-Assistant-Abnahme:** HA später im Zielnetz per REST oder gezieltem Kommando; das Gateway muss die neue Version und das Resultat melden können, ohne Bedienung am USB-Port.

## Aktuell vorbereitete Projektdateien

- `platformio_ota_lab.ini`: separates Flashpartition-/Updater-Compile-Labor, **nicht produktiv flashen**.
- `src/ota_lab_probe.cpp`: über `ENERGY_METER_OTA_LAB` eingeschaltete reine API-Compile-Probe, niemals aus der Anwendung aufgerufen.
- `tools/ota_lab_check.py`: Host-seitiger Firmware-Datei-Preflight (Format/Board/Größe/SHA256); **kein kryptographischer Device-Vertrauensnachweis**.
- `tools/test_ota_lab.py`: sieben hostseitige Positiv- und Ablehnungsfälle.
- `tools/check_flash_layout.py`: Layout-Guard für beide Builds, mit FS-overlap-Check im Labor.

## Befehle

```powershell
python -m platformio run                           # produktives V1.2.3-Linklayout
python -m platformio run -c platformio_ota_lab.ini # isolierter Labor-Compile/Linkcheck
python tools/test_ota_lab.py                       # 7/7 Negativ-/Positivtests
python tools/ota_lab_check.py .pio/build/ota_lab/firmware.bin .pio/build/ota_lab/ota-manifest.json
```

**Freigabe:** Aktuell nur OTA-Konzept-/Compiler-/Partitionstest, ausdrücklich **NO-GO für Installation ohne erreichbaren USB-Rettungszugang**. `v1.2.3` bleibt unverändert und der Home-Assistant-Einsatz kann vorläufig nur die Read-only-REST-Messwerte nutzen.

## Ergänzende harte Negativprüfung der Flash-Schranke
Der unsichere Standardfall wurde absichtlich als **nur temporäre Buildkonfiguration** kompiliert: voller 16-MiB-Linkwert und 2-MiB-LittleFS ohne Bankreserve. Der Build brach **erwartungsgemäß** ab mit `OTA_LAB_OVERLAP_BLOCKED: LittleFS 0x10DFF000..0x10FFF000 overlaps config sectors 0x10FFE000..0x11000000`. Die temporäre Testkonfiguration wurde danach entfernt. Der sichere OTA-Labor-Build und der unveränderte Produktions-Build wurden anschließend erfolgreich kompiliert; Produktionsbuild meldet weiterhin `FLASH_LAYOUT PASS` bei 143064 Byte und unveränderten Konfigurationsbanken. OTA-Labor: 169480 Byte, `OTA_LAB_LAYOUT PASS`, FS `0x10DFD000..0x10FFD000`, 7/7 Dateipreflighttests PASS. Weder wurde ein OTA-Upload durchgeführt noch eine Firmware auf dem Gerät geändert.
