# G41 – Firmware v1.3.12 manuell über Home Assistant installiert (LIVE PASS)

Datum: 2026-12-09. Gateway: 192.168.178.203, RP2040/W5500, Energy Meter HA-FU.

## Ziel und Ergebnis

**PASS:** Echte signierte Firmware v1.3.12 über einen manuellen Home-Assistant-`update.install`-Serviceaufruf auf der angeschlossenen Platine installiert. Die Firmware wurde **nicht** vom Entwicklungs-PC hochgeladen. Die Platine startete neu, meldete über `GET /api/v1/info` die exakte neue Version und alle drei Modbus-Zähler waren anschließend weiter erreichbar.

- Vorher: `EM-HA-FU-1.3.11-ota`; nachher: `EM-HA-FU-1.3.12-ota`.
- Home-Assistant-Integration: **0.3.0**, manuelle `UpdateEntityFeature.INSTALL`-Funktion freigegeben, **keine Auto-Updatefunktion**.
- GitHub-Release: `https://github.com/dayaftereh/energy-meter-ha-fu/releases/tag/v1.3.12`.
- Signiertes Asset: `energy-meter-ha-fu-v1.3.12-ota.ota`, **200328 Byte**, SHA256 `c4541052cfcf14bfbcbda677e368e2df3560b12d9a7efec6e459792435ee35e7`.
- Signatur: RSA-2048/SHA256, privater Schlüssel blieb außerhalb des Repositories und außerhalb von Home Assistant.
- OTA-PlatformIO-Build PASS, FS-/Konfigurationsbank-Overlap-Guard PASS; **66/66 HA-Regressionstests PASS**.

## Home-Assistant-Installationsablauf

1. GitHub-Release v1.3.12 angelegt und passendes, signiertes OTA-Paket hochgeladen. GitHub `releases/latest` meldete v1.3.12 mit exakt einem passenden Asset.
2. HA-Integration 0.3.0 installiert und nach `ha core check` HA-Core neu gestartet. Firmware-Update-Entity meldete `installed_version=v1.3.11`, `latest_version=v1.3.12`, `state=on`, `supported_features=1`.
3. Ein erster Dienstaufruf mit `version=v1.3.12` wurde mit HTTP500 abgelehnt: Diese Entity unterstützt nur `INSTALL`, nicht `SPECIFIC_VERSION`; **kein Firmware-Upload**.
4. Ein zweiter Test enthielt durch fehlerhafte Skriptänderung noch immer den Versionsparameter und wurde ebenso vor dem Flash abgelehnt.
5. Korrekt abgesetzter `POST /api/services/update/install` mit `{"entity_id":"update.flur_keller_energy_meter_keller_firmware","backup":false}` antwortete **HTTP 200**. Die manuell durchgeführte Installation hat die Firmware tatsächlich auf v1.3.12 umgestellt.
6. Home Assistant meldet danach `installed_version=v1.3.12`, `latest_version=v1.3.12`, `state=off`, `in_progress=false`.

## Daten- und Konfigurationsprüfung

Vor dem Update wurden die JSON-Endpunkte `/api/v1/info`, `/api/v1/config`, `/api/v1/devices`, `/api/v1/measurements` und `/api/v1/ota` in einem lokalen Runtime-Testordner gesichert (nicht in Git).

- Konfigurationsrevision vorher **37**, danach **37**.
- Gesamte `/api/v1/config`-JSON vor/nach OTA **byteinhaltsgleich nach JSON-Normalisierung**.
- Geräteinventar `/api/v1/devices` vor/nach OTA **identisch**: `m1:HWR`, `m2:Trockner`, `m3:Waschmaschine`.
- Nach Firmware-Neustart `/api/v1/measurements`: **3 Slaves**; signierter OTA-Endpunkt meldet weiterhin Unterstützung.
- Home-Assistant-WebSocket-Status nach OTA: **27 Messsensoren, 27 numerische Werte, 0 unavailable**. Spannung m01 232.245 V, m02 232.271 V, m03 234.262 V.
- Gateway-Entitäten IP und MAC bleiben erhalten.

## Wichtig: ausdrückliche Risikoentscheidung

Der Betreiber hat am 2026-12-09 **ausdrücklich** verlangt, jetzt ein neues Release zu bauen, zu veröffentlichen und auf der installierten Platine über Home Assistant zu flashen; die bisherige Recovery-Abnahme sollte diesen Test nicht blockieren. Entsprechend wurde der **manuelle** `INSTALL`-Pfad freigegeben.

**Rest-Risiko:** Automatische Wiederherstellung eines zwar korrekt signierten, aber nicht mehr bootenden Images ist weiterhin nicht getestet/garantiert. Ebenso fehlt der physische Power-Cut-Test während der OTA-Bootloader-Kopierphase. Bei einem solchen Fehler kann USB/BOOTSEL-Recovery erforderlich sein. Es gibt keine automatische Firmwareinstallation. Die G39-Labor-Gates bleiben als zusätzliche Robustheitsabnahme offen.

## Repository

Code-Commit `1741b42` wurde einschließlich Integration 0.3.0, Firmwareversionsmarker v1.3.12 und signiertem Asset auf `origin/main` gepusht; Git-Tag `v1.3.12` und offizielles Release veröffentlicht. Dieses Protokoll dokumentiert den anschließenden Live-E2E-Nachweis.
