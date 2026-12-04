# G10 – Signed REST-OTA auf realem RP2040/W5500 erfolgreich getestet

**Datum:** 2026-12-05  
**Branch:** feature/ota-lab (experimentell); stabiler Release auf main: v1.2.3.  
**Zielgerät:** RP2040-UID E462644007344333, 16 MiB Flash, W5500 DHCP-IP 192.168.5.200 (temporäre DHCP-Adresse), Modbus RTU/RS485, 4 konfigurierte Slaves.  
**Hardwarestand:** KiCad RC0.6.58.

## Tatsächliche Hardwaretestergebnisse

1. **Startzustand:** EM-HA-FU-1.2.3 auf echter Hardware, UID bestätigt, A/B-Config-Bank0 Revision22 gültig, Bank1 Revision23 gültig, vier Zähler.
2. **Bootstrap per USB:** Einmaliger Flash der speziell partitionierten OTA-fähigen Firmware **EM-HA-FU-1.3.0-ota** via PicoTool `load -v -x`. Firmwareversion über USB bestätigt, DHCP und 4 Zähler erhalten.
3. **REST-API aktiv:** `GET http://192.168.5.200/api/v1/ota` meldete `ota_supported=true`, `mode=signed_rsa2048_pkcs1_sha256`.
4. **Schlechte RSA-Signatur:** Modifiziertes Signaturbyte per POST übertragen. HTTP **400** `signature_invalid`, keine Aktivierung und keine Änderung am System.
5. **Erstes echtes LAN-Update:** Signiertes `firmware.bin + 256B Signatur` als `application/octet-stream` an `POST /api/v1/ota`. HTTP **200** `status=staged`. Nach Neustart **EM-HA-FU-1.3.1-ota** bestätigt.
6. **Zweites echtes LAN-Update:** **V1.3.1-ota → V1.3.2-ota** ausschließlich über REST, HTTP200, USB und REST bestätigen die neue Version, vier Zähler und A/B-Flash Revision23 intakt.
7. **Vier zusätzliche negative REST-Tests:** Falscher Board-Typ (400), übergroßer Content-Length (400), manipulierte RSA-Signatur (400), abgebrochene Verbindung nach 4096 Byte statt vollständigem Upload (kein Neustart, `short_upload`). **4/4 PASS** und Ausgangsversion unverändert.
8. **Drittes echtes LAN-Update:** **V1.3.2-ota → V1.3.3-ota** HTTP200; der aktualisierte Python-Upload-Client prüft selbständig per `GET /api/v1/info` die exakte Zielversion und meldet `OTA_VERIFIED`.
9. **Viertes echtes LAN-Update:** **V1.3.3-ota → V1.3.4-ota**, HTTP200 und `OTA_VERIFIED EM-HA-FU-1.3.4-ota device_ip 192.168.5.200`. Die finalen QA-Messungen: DHCP PASS, Netzwerk wieder erreichbar, beide Configbanken gültig (22/23), 4 aktive Zähler. Modbus je **12 erfolgreiche Transaktionen pro Slave, 0 Timeouts/CRC-Fehler** im Beobachtungsfenster; Error-LED `HEALTHY`.
10. **Original-Build geschützt:** Separater normaler PlatformIO-Build PASS, Labor-Build mit 2 MiB LittleFS PASS, der absichtlich unsichere Standard-LittleFS-Layout-Build wurde vom Flash-Guard mit `OTA_LAB_OVERLAP_BLOCKED` abgewiesen.
11. **Host-Vorprüfung:** 7/7 Dateimanifest-/Integritäts-Positiv- und Negativtests PASS.

**Ergebnis:** Funktionale, signaturgeschützte REST-Firmwareupdates auf der **echten angeschlossenen Platine** sind nachgewiesen. Die Firmware wurde **nicht nur kompiliert**, sondern wiederholt ohne USB über Ethernet übertragen, installiert und nach jedem Neustart abgefragt.

## REST-API

`GET /api/v1/ota`: OTA-Capability/Status: `ota_supported`, `mode`, `state`, `accepted`, `rejected`, `max_image_bytes`, `requires_usb_recovery_test`.

`POST /api/v1/ota`: `Content-Type: application/octet-stream`, Header `X-OTA-Board: energy-meter-ha-fu/rp2040-w5500`. Body: **exakt Firmware .bin + 256-Byte-RSA-SHA256-Signatur**, keine ZIP-/UF2-Datei, kein multipart, kein Chunked Transfer. Maximal 1 966 080 Byte Firmware plus 256-Byte Signatur. Nach vollständigem Upload: digitale RSA-Signatur verifizieren, nur bei Erfolg OTA-Bootloader-Kommando in LittleFS anlegen, HTTP200 an Client, ca. 3 Sekunden später reboot.

`GET /api/v1/info`: exakte laufende Firmware-Version; nach OTA neu abrufen. `GET /api/v1/config`: Revision23 und 4 aktive Slaves nach Updates.

Die vollständigen API-Hinweise liegen unter `docs/api-v1.md` und auf dem Gerät unter `GET /api/v1/docs.md`.

## Signatur und Upload

**Einmalige Schlüssel-Erzeugung:** `powershell -File tools/provision_ota_key.ps1`. Das Tool legt den **privaten RSA-Schlüssel außerhalb des Repositories** unter `C:\ASH\Workspace\Secrets\energy-meter-ha-fu-ota\ota-rsa-private.xml` ab und schreibt ausschließlich den öffentlichen Schlüssel nach `src/ota_public_key.h`. **Den privaten Schlüssel weder in Git noch auf Home Assistant hochladen.** Die Datei wurde nur einmal erzeugt; das Provisionierungsskript verweigert ein Überschreiben.

**Build (LLO Desktop Agent, Experimentzweig):**
~~~powershell
python -m platformio run -c platformio_ota_lab.ini
~~~

**Signieren (nur vertrauenswürdiger Entwicklungsrechner):**
~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/ota_sign.ps1 -Binary .pio/build/ota_lab/firmware.bin -Output .pio/build/ota_lab/firmware.ota
~~~

**Über REST aktualisieren und neuen Start verifizieren:**
~~~powershell
python tools/ota_upload.py --url http://192.168.5.200 --expect-version EM-HA-FU-1.3.4-ota .pio/build/ota_lab/firmware.ota
~~~

**Ohne Python-Client ist der HTTP-Upload auch mit cURL möglich:**
~~~text
curl --http1.1 -H "Content-Type: application/octet-stream" -H "X-OTA-Board: energy-meter-ha-fu/rp2040-w5500" --data-binary @firmware.ota http://DEVICE-IP/api/v1/ota
~~~

Der REST-Upload läuft direkt über W5500/Ethernet; **kein USB-Kabel ist für weitere Updates erforderlich**, sobald die OTA-Bootstrap-Firmware installiert ist und die neue Firmware korrekt bootet. Der Python-Client bestätigt das tatsächliche Firmware-Label.

## Home Assistant am späteren Einsatzort

Home Assistant selbst braucht nur Netzwerkzugriff auf das Gerät und eine **bereits signierte** `.ota`-Datei. Ein Add-on oder Skript mit Python3 kann `tools/ota_upload.py` ausführen und sein Ergebnis `OTA_VERIFIED` kontrollieren. Für den Home-Assistant-Host sind kein RP2040-USB-Adapter und **kein privater Signierschlüssel** erforderlich. Praktisch empfiehlt sich ein schreibgeschütztes lokales Verzeichnis für signierte Firmware-Artefakte und ein bewusst auszulösender Wartungs-Button bzw. eine Automation, nicht ein beliebiger Dateiupload aus dem Internet. Eine fertige Home-Assistant-Custom-Integration / Discovery ist **noch nicht installiert**.

## Sicherheitsgrenzen – NOCH KEINE ZÄHLERSCHRANK-FREIGABE

Die wichtige Unterscheidung: **Funktionierendes OTA über REST** ist jetzt nachgewiesen, aber die **Unzugänglichkeits-/Recovery-Anforderung** noch nicht vollständig abgesichert:

- Ein korrekt signiertes, aber nicht mehr bootendes Firmwareimage kann den Netzwerkzugriff verhindern. Arduino-Pico Standard-OTA garantiert keinen automatisch bootfähigen bekannten Zweitslot nach einem solchen Update. **Ein solches App-Failover ist nicht implementiert und nicht getestet.**
- Kein physischer Power-Cut-Test während des Bootloader-Kopiervorgangs. Die Wiederaufnahme nach einem abgebrochenen *HTTP*-Upload ist dagegen erfolgreich getestet.
- HTTP hat kein TLS; auf dem **vertrauenswürdigen LAN** kann ein anderer Teilnehmer signierte ältere Images wiederholt hochladen (Replay/Downgrade) oder Uploadversuche senden. RSA verhindert nicht sämtliche Angriffe, sondern schützt die Herkunft/Integrität der ausführbaren Firmware. Für Home Assistant später Netzwerksegmentierung, ggf. authentifizierter HTTPS-Reverse-Proxy und Versionspolitik einplanen.
- 32-Slave-Performance und DAC-V2-Last-/Exportregister weiterhin außerhalb dieser OTA-Abnahme.
- Beim dauerhaften Einbau im Zählerschrank die physische Recoverability (USB/BOOTSEL-Servicezugang oder dedizierter Netzwerk-Recovery-Bootloader) erst freigeben, wenn echter Ausfall eines *formal gültigen* Updates mit automatischem Fallback geprüft wurde.

## Git-/Release-Organisation

Stabile, bereits freigegebene Software: `main`, Tag `v1.2.3`, die Dateien und KiCad-Snapshot bleiben unangetastet.

OTA-Implementierung, RSA-Public-Key, Testskripte, Build-Guard, Dokumentation und signierter Labor-Artifact sind im Branch `feature/ota-lab`. Die signierte `releases/energy-meter-ha-fu-v1.3.4-ota.ota` enthält den **öffentlichen, signierten** Auslieferungscode, **keinen privaten Schlüssel**; die UF2-Datei `releases/energy-meter-ha-fu-v1.3.0-ota-bootstrap.uf2` ist für die erste USB-Installation oder Recovery.

Es ist weiterhin **kein Remote-GitHub-Repository konfiguriert**; lokale Commits und Bundle sind gültig, ein GitHub-Push wurde nicht durchgeführt.

## Prüfsummen der bereitgestellten Test-Artefakte
- Signiertes OTA-Paket V1.3.4: SHA256 2c1ded16e4d33d52ba1d27fe49e9fca5503b30bf8082c58566a018d252c4345d (181400 Bytes).
- Einmaliger USB-Bootstrap V1.3.0 OTA: SHA256 e6e916cc5e6cc898c2a1d46e88d21998bf20fc06ba1a6d1a9d49c858fee1e49e (362496 Bytes).
- G10-Abschluss: GET / HTTP 200 (31348 Bytes), GET /api/v1/docs.md HTTP 200 (8743 Bytes) einschließlich signierter OTA-API-Referenz, GET /api/v1/info meldet EM-HA-FU-1.3.4-ota und Konfigurationsrevision23 mit 4 Slaves.
- QA durch Script tools/test_ota_rest.py: 4/4 negative Fälle; tools/test_ota_lab.py: 7/7 Offline-Checks.

Die Beispielintegration für Home Assistant liegt unter examples/home_assistant/ota_shell_command.yaml. Diese Beispielkonfiguration wurde nicht auf Home Assistant installiert, weil der spätere Zielhost noch nicht angebunden ist.
