# G13 – MIT-Open-Source-Release und GitHub-Updateprüfung

**Stand:** 2026-12-05

## Lizenzierung

Die ursprünglichen Projektbeiträge werden unter der MIT-Lizenz in `LICENSE` veröffentlicht. Dies umfasst Original-Firmware, Original-Weboberfläche, eigene Home-Assistant-Komponenten und originale Hardware-Entwurfsunterlagen, soweit die jeweiligen Beitragenden die Verwertungsrechte besitzen.

**Drittmaterial kann nicht allein durch den Projektinhaber auf MIT umgestellt werden.** Hinweise und offene Rechteprüfung: `THIRD_PARTY_NOTICES.md`. Dazu gehören besonders die Arduino-Ethernet-Bibliothek mit eigenen Autorenhinweisen, fremde Datenblätter und teils externe 3D-Modelle/Footprints. Die Veröffentlichung als Public Repository ersetzt nicht den Rechtecheck.

## Updatearchitektur

Das öffentliche GitHub-Repository ist `https://github.com/dayaftereh/energy-meter-ha-fu`.

Für Firmware-Updates sollen **offizielle stabile GitHub Releases**, nicht lediglich Git-Tags oder beliebige Commits, als Veröffentlichungsquelle dienen. Der Endpunkt lautet:

`https://api.github.com/repos/dayaftereh/energy-meter-ha-fu/releases/latest`

Ein Firmware-Release mit Version `v1.4.0` benötigt **genau ein** signiertes RP2040-OTA-Paket als GitHub Release Asset mit dem Dateinamen

`energy-meter-ha-fu-v1.4.0-ota.ota`

Optional kann eine USB-Recovery-`.uf2`, ein Changelog und ein maschinenlesbares Manifest ergänzt werden. Ein Release **ohne geeignetes signiertes .ota-Asset** gilt **nicht** als installierbares OTA-Update.

## Host-seitiger Release-Checker (Prototyp)

`tools/github_release_update.py`:

- Ruft das neueste stabile GitHub Release über die GitHub-HTTPS-API ab.
- Prüft Release-Status, semantische Versionsnummer, Dateinamen, Download-Host und Dateigröße.
- Vergleicht numerisch gegen die installierte Version; Downgrades und gleiche Version werden nicht installiert.
- Bei noch keinem veröffentlichten stabilen Release: `status=no_stable_github_release`, `update_available=false`.
- **Standardmodus prüft nur.** Kein Download und kein Firmware-Flash ohne explizites `--install`.
- Nach `--install` lädt ein Windows/Linux/Home-Assistant-Host die signierte OTA-Datei und überträgt sie über die bestehende REST-API `POST /api/v1/ota`. Der RP2040 verifiziert weiterhin selbst die fest einkompilierte **RSA-2048/SHA-256-Signatur**. Optionales GitHub-Asset-SHA256 dient nur zusätzlicher Integritätskontrolle.
- Nach dem Update wird durch `firmware/tools/ota_upload.py` die exakte erwartete Version von `GET /api/v1/info` kontrolliert.

Beispiele vom Monorepo-Root:

~~~powershell
python tools/github_release_update.py --current 1.3.4
python tools/test_github_release_update.py
~~~

Zukünftiges bewusstes Installieren eines realen freigegebenen Releases (nicht automatisch ausführen):

~~~powershell
python tools/github_release_update.py --current 1.3.4 --install --device-url http://GATEWAY-IP --expect-firmware EM-HA-FU-1.4.0-ota
~~~

Das **private OTA-RSA-Signiermaterial darf niemals im öffentlichen Git-Repository, in einem GitHub Release, einem Home-Assistant-Addon oder einer Browser-Webseite liegen**. Die `.ota`-Datei darf öffentlich veröffentlicht werden.

## Stand der aktuellen GitHub-Veröffentlichungen

Der bisherige Release `v1.2.3` und Testtag `ota-lab-v1.3.4-tested` existieren zunächst **als Git-Tags**. Ein Abruf von `/releases/latest` am 2026-12-05 ergab **HTTP 404**. Es existiert demnach noch kein entsprechendes stabiles GitHub Release zur Installation.

**Labor-Firmware ist nicht als stabilen Release veröffentlichen:** Der tatsächliche RP2040 läuft mit `EM-HA-FU-1.3.4-ota`, die signierte REST-OTA-Funktion wurde bereits mehrfach erfolgreich real auf Hardware getestet. Ein defektes, gültig signiertes Image hat aber noch keinen nachgewiesenen automatischen Recovery-/Rollback-Weg. Zusätzlich fehlen physische Stromausfalltests. Vor dem endgültigen Einbau hinter unzugänglichem USB müssen diese Gates bestanden werden.

## Noch nicht implementierte Komponenten

- Es gibt **noch keinen Release-Checker direkt in der RP2040-Web-HMI** und kein `GET /api/v1/update-check` auf der Hardware.
- Die native Home-Assistant-Integration steht noch aus. Vorgesehen: Release-Abfrage auf dem HA-Host per HTTPS (statt TLS-Stack auf RP2040), Update-Entität, manuell bestätigter signierter OTA-Transfer zum Gerät und Versions-/Healthcheck nach Reboot.
- Zusätzlich zu host-seitigem Downgrade-Block sind eine geräteseitige Anti-Downgrade-Policy, Zugriffs-/Replay-Schutz für OTA und ein bestätigter, hardwareseitiger Recovery-Pfad offen.
- Ein direkter GitHub-Download durch die Geräte-Webseite darf nicht als sicherer oder funktionsfähiger Netzwerkpfad vorausgesetzt werden, bevor Browser-CORS, private-network restrictions und Signaturlogik gezielt getestet sind.

## Open-Source-Releaseprozess

1. Originalquellen, Hardwarefreigabe und Drittmaterialrechte prüfen.
2. Version festlegen und Firmware bei einem vertrauenswürdigen Host mit dem **extern aufbewahrten privaten Schlüssel** signieren.
3. Das signierte `.ota` und optional `.uf2` erzeugen, die Paket-SHA256 dokumentieren.
4. Signierten Firmwaretest über bestehende REST-API unter USB-Rettungsmöglichkeit durchführen, Konfiguration und vier Modbus-Geräte nach Reboot prüfen.
5. Release-Tag und öffentliche GitHub-Release-Assets veröffentlichen, ausführliche Release Notes und bekannte Sicherheitsgrenzen dokumentieren.
6. GitHub-Release-Checker ohne Installation ausführen; danach im freigegebenen Wartungsfenster gezielt `--install` testen.

**Besondere Regel:** Das Vorhandensein eines Public Repositorys oder eines GitHub Release Assets ist **kein Vertrauensnachweis**. Nur die Firmware-eigene RSA-Prüfung kann eine signierte Firmware zulassen.
