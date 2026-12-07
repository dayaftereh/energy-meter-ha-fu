# G23 – Home Assistant Firmware-Update-Entitaet / GitHub Releases

**Stand 2026-12-07:** Home-Assistant-seitige Release-Erkennung und kontrollierte signierte OTA-Transportlogik vor der Installation entwickelt. **Keine Update-Installation aktiviert** und kein echtes OTA durch Home Assistant getestet.

## Implementiert

- Native HA-Updateplattform unter `custom_components/energy_meter_ha_fu/update.py`; je Gateway eine eigene, stabile Firmware-Update-Entity (MAC-basierte `unique_id`) mit `UpdateDeviceClass.FIRMWARE`.
- Home Assistant ruft die GitHub-Releaseinformationen hostseitig ueber HTTPS ab. Geplanter Scanrhythmus: **alle sechs Stunden**. Die `installed_version` leitet sich aus der vom RP2040 gemeldeten `EM-HA-FU-1.3.4-ota`-Versionskennung ab; numerischer Semver-Vergleich (auch `1.10.0` korrekt groesser als `1.9.9`).
- Zulassung ausschliesslich eines offiziellen, stabilen `vX.Y.Z`-GitHub Releases mit genau einem signierten OTA-Asset `energy-meter-ha-fu-vX.Y.Z-ota.ota`. Unsichere/abweichende Download-Hosts, fehlende/mehrfache Assets, falsche Version und falsche Dateigroesse werden abgewiesen.
- Bei `GET https://api.github.com/repos/dayaftereh/energy-meter-ha-fu/releases/latest` mit **404** gibt die HA-Entity **kein verfuegbares Update** aus, keine Phantomversion.
- Im separaten `release.py` existieren hostseitige Bausteine zum begrenzten Download des signierten `.ota`-Pakets, optionaler SHA256-Pruefung, Abfrage der signierten OTA-Faehigkeit des RP2040, `POST /api/v1/ota` mit `X-OTA-Board`, und nachfolgender Versionspruefung via `GET /api/v1/info`. Die **RP2040-eigene RSA-2048/SHA256-Pruefung bleibt verbindlich**; private Signaturschluessel werden nie in HA oder GitHub abgelegt.

## Strenges Installations-Gate

In `update.py` ist **`ALLOW_FIRMWARE_INSTALL = False`** und `_attr_supported_features = 0`. Die HA-Update-Entity stellt deshalb **keinen Installationsknopf** bereit. Ein direkter `async_install`-Aufruf verweigert die Installation ebenfalls.

**Grund:** Es gibt bisher keinen nachgewiesenen Remote-Recovery-Pfad bei zwar signierter, aber nicht mehr bootfaehiger Firmware; Power-Cut-/Rollback-Tests am realen Board sind offen. Ausserdem gibt es noch kein stabiles GitHub Release mit offiziell freigegebenem `.ota`-Asset.

Erst nach physischer Abnahme sind `UpdateEntityFeature.INSTALL`, Bedienfreigabe und End-to-End-Versionstest verantwortbar. Die bloße Public-Repo-Verfuegbarkeit ist keine Sicherheitserlaubnis.

## Tests

`home-assistant/tests/test_client_coordinator.py`: installierte Version, Update-Entity-Semver, das Fehlen stabiler GitHub Releases, korrektes Auswaehlen signierter Releaseassets, Reject von falschem Host, Draft/Prerelease oder uebergrossen OTA-Dateien, Install-Sperre und keine Updatephantomversion. Insgesamt **58/58 Offline-HA-Tests** bestanden.

Die Abnahmearbeit **vor** einer Installation ist damit hinsichtlich Release-Erkennung vorbereitet; das freigegebene reale signierte Update bleibt eine gesonderte Hardwareaufgabe. Keine Veraenderung an der produktiven Home-Assistant-Installation, keine neue Firmware auf RP2040.

Quelle fuer UpdateEntity-API (Stand 2026): https://developers.home-assistant.io/docs/core/entity/update/
