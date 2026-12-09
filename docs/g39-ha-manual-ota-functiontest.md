# G39 – Home Assistant: manueller Firmware-OTA-Funktionstest

Stand: 2026-12-09. Status: **Vorbereitung und nichtschreibender Live-Preflight abgeschlossen; Installation bewusst nicht freigegeben.**

## Ziel / Bedienkonzept

- Home Assistant prüft per GitHub Releases auf eine neue **offizielle, stabile, signierte** Gateway-Firmware.
- Die Entität `update.flur_keller_energy_meter_keller_firmware` zeigt installierte und neue Version.
- Der Benutzer entscheidet und klickt ausdrücklich **Installieren**. **Keine automatische Firmwareinstallation.**
- Home Assistant lädt die signierte OTA-Datei auf den HA-Host, prüft Release, Datei, Größenlimit, Version und ggf. SHA256; das Gerät prüft zusätzlich seine eigene RSA-2048/SHA256-Signatur.
- Nach dem Update wird die neue Version über `GET /api/v1/info` bestätigt und geprüft, ob Messgeräte/Modbus/DHCP wieder verfügbar sind.

## Ist-Zustand / Live-Preflight

- Gateway: `192.168.178.203`, Firmware `EM-HA-FU-1.3.11-ota`.
- Home-Assistant-Integration: `0.2.0`.
- Update-Entität registriert; derzeit installierte = neueste gemeldete Version `v1.3.11`, kein angebotener Installieren-Button.
- Read-only Preflight auf Gateway bestanden: `OTA_READ_ONLY_PREFLIGHT_PASS`, signierter Modus `signed_rsa2048_pkcs1_sha256`, drei konfigurierte und drei auswertbare Slaves.
- Historische G10-Live-Tests bestätigen mehrere echte REST-OTA-Updates per LAN, Signaturreject und unterbrochenen Upload. **Das ist noch kein Beweis** für Recovery nach einem korrekt signierten, aber nicht bootfähigen Image.
- `ALLOW_FIRMWARE_INSTALL = False` und `UpdateEntityFeature(0)` bleiben bis zur Hardwareabnahme gesetzt.

Read-only Vorprüfung auf dem LLO Desktop Agent (keine Änderung an Firmware/Flash/HA):

```powershell
C:\ASH\Tools\python-3.13.15\python.exe firmware\tools\ota_preflight.py --gateway http://192.168.178.203
```

## Verbindliche Abnahme-Gates

| Gate | Durchführung | PASS-Kriterium |
|---|---|---|
| G39-A – Grundzustand | Read-only Preflight; HA-Version; 3 Slots; Energiezählerwerte/Configbank-Revision sichern | Alle GETs gesund; Zustand dokumentiert |
| G39-B – Signatur/Manifest | Offline manipulierte Signatur, falscher Boardtyp, falscher Release-Host, Version, Asset-Hash | Jede fehlerhafte Variante wird vor Flash abgewiesen |
| G39-C – Uploadabbruch | Auf **Laborboard** signierten OTA-Upload gezielt unterbrechen | Alte Firmware startet, Konfigurationsbanken bleiben intakt |
| G39-D – Stromausfall | **Laborboard** mit physischem Zugriff/USB-Recovery: Strom während Staging und Bootloader-/Kopierphase unterbrechen | Vorheriger bootfähiger Zustand bleibt erreichbar **oder** dokumentierte, getestete autonome Recovery greift |
| G39-E – Nicht bootfähiges, aber signiertes Image | Isoliertes Laborboard, sicherer Recovery-Zugang; keine produktive Messplatine verwenden | Nach fehlgeschlagenem Boot erfolgt automatisches Rollback ohne physischen Eingriff; keine Daten-/Konfigurationsverluste |
| G39-F – HA manuelle Installation | Erst nach C–E bestanden: offizielles signiertes Test-Release > installierte Firmware; Installation per HA-UI klicken | Button nur bei gültigem Update; kein Auto-Install; neue Version bestätigt, 3 Slaves erreichbar, Messdaten plausibel |
| G39-G – Regression | HA 60+ Unit Tests, Firmware Builds, HA Core Check, Modbus/RS485-Stabilitätsfenster | Keine neuen Fehler, kein Bus-Mehrverkehr durch HA, vor/nach OTA gleiche Konfiguration |

**Stop-Regeln:** Wenn Recovery nicht ohne USB vor Ort nachweisbar ist, Installieren-Button **nicht** aktivieren. Wenn ein Hardwaretest scheitert, Flash-/Release-Gate geschlossen halten. Kein Test mit vorsätzlich defektem Image auf dem eingebauten Gateway.

## Freigabe nach Gates C–E

1. Erst dann `UpdateEntityFeature.INSTALL` in HA aktivieren und das aktuell doppelt abgesicherte `ALLOW_FIRMWARE_INSTALL`-Gate bewusst ändern; `UpdateEntityFeature(0)` bleibt bis dahin gesetzt.
2. Installation muss manuell vom Benutzer ausgelöst werden. Ein planmäßiger Scan darf ausschließlich Metadaten abrufen.
3. Der vorhandene hostseitige Signed-OTA-Pfad aus `release.py` bleibt maßgeblich; keine privaten Schlüssel auf dem HA-Host.
4. Integration bei dieser Codeänderung von 0.2.0 auf 0.3.0 anheben, Unit Tests ergänzen, reale E2E-Abnahme protokollieren, Git-Checkpoint committen.
5. Updates per GitHub Releases nur für freigegebene, signierte `.ota`-Assets; kein Direktflash beliebiger Dateien.

## Abgrenzung

Der jetzige Stand ist **Testvorbereitung**, kein erfolgreiches HA-Installations-E2E. OTA-Fähigkeit des RP2040 und die bestehende read-only Update-Entität sind belegt. Ein Echtflash, die Stromausfall-/Recovery-Tests und die Freischaltung von HA INSTALL stehen noch aus.
