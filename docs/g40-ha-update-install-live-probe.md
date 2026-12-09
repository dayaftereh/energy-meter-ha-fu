# G40 – Home Assistant Firmware-Installationsaufruf: Live-Prüfung

Datum: 2026-12-09. Gateway: `192.168.178.203`. Installierte HA-Integration: `0.2.0`.

## Testziel

Den Home-Assistant-seitigen Installationsaufruf nach ausdrücklicher Nutzerfreigabe tatsächlich absetzen und prüfen, ob eine geschützte Installation fälschlich erfolgt. **Kein Testimage senden** und keine Recovery-Gates umgehen.

## Beobachtung

Mit dem vorhandenen authentifizierten Home-Assistant-Token wurde zunächst `GET /api/states/update.flur_keller_energy_meter_keller_firmware` abgefragt. Ergebnis:

- `state=off`
- `installed_version=v1.3.11`
- `latest_version=v1.3.11`
- `supported_features=0`

Anschließend wurde nur die Energy-Meter-Entität via regulärem Home-Assistant-Service `POST /api/services/update/install` mit `{"entity_id":"update.flur_keller_energy_meter_keller_firmware"}` adressiert. Der Aufruf wurde mit **HTTP 400** abgewiesen. Ein erneuter Zustandsabruf bestätigte dieselbe installierte Version `v1.3.11` und `supported_features=0`.

Ergebnis: `HA_OTA_INSTALL_GUARD_PASS`. In diesem Test wurde **kein Paket zum RP2040 hochgeladen**. Installation durch HA bleibt bewusst gesperrt.

## Was bereits funktioniert

- Signierter OTA-Transport auf echter RP2040-Hardware (siehe `docs/g10-ota-live-rest-e2e.md`), mehrere erfolgreich verifizierte Versionssprünge bis v1.3.4.
- Live-Gerät meldet `EM-HA-FU-1.3.11-ota`, `GET /api/v1/ota` meldet `ota_supported=true` und `signed_rsa2048_pkcs1_sha256`.
- Home-Assistant-Update-Entität, installierte Firmware-Version, manueller Servicepfad und Sperrprüfung.

## Offene Freigabe

Es existiert aktuell kein neueres angebotenes signiertes Firmware-Release als `v1.3.11`. Der Installationsbutton würde daher selbst bei gesetzter INSTALL-Fähigkeit noch kein nutzbares Update anbieten. Tests der Hardware-Recovery nach signiertem defektem Image und Stromausfall während Bootloader-Kopiervorgang stehen aus. Diese müssen am rückholbaren Laborgerät bestanden werden, bevor `UpdateEntityFeature.INSTALL` für die produktive Integration aktiviert wird.

Die Nutzerfreigabe zur Prüfung ist dokumentiert; es wurde nichts verändert, was das Gateway bricken könnte.
