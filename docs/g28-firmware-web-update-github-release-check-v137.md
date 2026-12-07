# G28 – Firmwareaktualisierung in der Geräteverwaltung

**Datum:** 07.12.2026
**Firmware:** `EM-HA-FU-1.3.7-ota`
**Status:** Entwicklungs-Build mit signiertem OTA-Paket; **nicht** auf das Live-Gateway installiert.

## Neue Bedienung

Unter **Geräteverwaltung** erscheint eine weitere Karte **Firmware aktualisieren**. Die Karte enthält:

- Installierte Firmwareversion aus `GET /api/v1/info`.
- OTA-Unterstützung und Status aus `GET /api/v1/ota`.
- Schaltfläche **Nach Updates suchen**. Der Browser fragt `https://api.github.com/repos/dayaftereh/energy-meter-ha-fu/releases/latest` ab und prüft das neueste stabile Release, die numerische Versionsordnung (Semver), den exakten Namen des signierten OTA-Artefakts, dessen Größe und den zulässigen GitHub-Downloadpfad.
- Anzeige, ob das gefundene Release neuer als die installierte Firmware ist. Direkter Link zum GitHub-Releases-Bereich beziehungsweise – bei vorhandenem passenden Asset – zur `.ota`-Datei.
- Dateiauswahl ausschließlich für signierte `.ota`-Pakete und **Firmware installieren**. Der Upload erfolgt über `POST /api/v1/ota` mit `application/octet-stream` sowie `X-OTA-Board: energy-meter-ha-fu/rp2040-w5500`. Das Gerät kontrolliert eigenständig die RSA-2048/SHA256-Signatur und lehnt ungültige Pakete ab.
- Die Upload-Schaltfläche ist zunächst gesperrt und wird nur bei gültiger Dateiendung, passender Mindest-/Maximalgröße und vom Gateway gemeldeter signierter OTA-Unterstützung freigegeben.
- **Explizite Sicherheitsbestätigung** unmittelbar vor dem Upload: USB-Recovery muss verfügbar sein; unterbrechungsfreie Stromversorgung wird empfohlen, da signierte, aber unbootbare Images nicht automatisch gerettet werden können.

**Kein automatisches Flashen aus GitHub.** Die Releaseprüfung allein startet niemals ein Update; der Benutzer muss eine Datei auswählen und den Vorgang ausdrücklich bestätigen. Scheitert die Online-Prüfung oder existiert noch kein offizielles stabiles Release, bleibt ein manueller GitHub-Releases-Link als Fallback.

Die komplette Oberfläche und die Texte stehen in Deutsch und Englisch zur Verfügung.

## Wichtig: Einmaliger Bootstrap von der bisherigen V1.3.4

Die derzeit eingesetzte Firmware **V1.3.4 besitzt noch keinen Browser-Upload-Bereich**. Um ihn erstmals verfügbar zu machen, ist daher ein **einmaliger manueller Netzwerkupload** mit dem bereits bestehenden Script notwendig. **Der folgende Befehl wurde dokumentiert, aber nicht ausgeführt:**

Auf dem LLO Desktop Agent in einer PowerShell im Projektverzeichnis:

```powershell
& 'C:\Users\LLO\.platformio\penv\Scripts\python.exe' firmware\tools\ota_upload.py --url http://192.168.5.200 --expect-version EM-HA-FU-1.3.7-ota firmware\.pio\build\ota_lab\EM-HA-FU-1.3.7-ota.ota
```

Danach kann im Browser `http://192.168.5.200/` -> **Geräteverwaltung** -> **Firmware aktualisieren** geöffnet werden. Für künftige Firmwareversionen genügt die neue Karte mit einem passenden signierten `.ota`-Paket.

**Voraussetzungen für den Erst-Upload:** Direkter Zugang zum RP2040 und vorhandene USB-Recovery-Möglichkeit, stabile Stromversorgung, bestätigter Geräte-OTA-Status. Die alten Konfigurations-Flash-Bänke werden durch den Firmware-Build nicht überschrieben; der Flash-Layout-Guard wurde ausgeführt. Es wird keine automatische Recovery gegen jedes mögliche fehlerhafte signierte Image behauptet.

## Build-/Prüfprotokoll

- `firmware/platformio_ota_lab.ini` – OTA-Labor-Build, keine Produktionsfreigabe.
- Lokale Firmwaredateien unter `firmware/.pio/build/ota_lab/` auf dem LLO Desktop Agent. Die signierte `EM-HA-FU-1.3.7-ota.ota` enthält das Image plus 256-Byte-RSA-Signatur.
- Statische Web-UI-Prüfung: `firmware/tools/check_firmware_web_ui.py`; JavaScript-Syntaxprüfung mit `node --check`.
- Firmware-/HA-/Release-Regressionstests bleiben verpflichtend.
- No Home Assistant installation, no RP2040 flash, no GitHub Release publication was performed as part of implementation.

**Anmerkung:** GitHub-Releases-Prüfung setzt Internetzugang des Browsers voraus, nicht des RP2040. Das Gateway benötigt hierfür keine direkte HTTPS-Verbindung.
