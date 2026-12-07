# G17 – Home Assistant Custom Integration v0.1.0: Grundgeruest

**Stand:** 2026-12-07 – Roadmap-Aufgabe 2 (Grundgeruest), kein produktives Deployment.

## Verzeichnisstruktur

Die HACS-konforme **installierbare** Custom Integration liegt am Repository-Root unter:

`custom_components/energy_meter_ha_fu/`

Das Unterverzeichnis `home-assistant/` enthaelt weiterhin die Roadmap, API-Fixtures und Testprogramme. Eine verschachtelte Installation unter `home-assistant/custom_components/` waere fuer das Public-HACS-Monorepo nicht korrekt. Das optionale Root-`hacs.json` enthaelt Name und README-Rendering.

- `manifest.json`: Domain `energy_meter_ha_fu`, `config_flow=true`, lokale Pollingklasse, Version `0.1.0`, GitHub-Dokumentation und Issue-Tracker.
- `const.py`: Domain, Host- und MAC-Schluessel.
- `discovery.py`: hostseitig testbare Normalisierung eines lokalen HTTP-Hostnamens/IP und Validierung des echten Geraetetyps.
- `config_flow.py`: manuelle Einrichtung mit `GET /api/v1/info` und `GET /api/v1/network`. Der Nutzer gibt IP/Hostname an; der Flow prueft API-Version, Firmware-Namen und MAC und legt die stabile `unique_id` anhand der **MAC**, nie der IP, an. Ein bereits vorhandener Eintrag bekommt eine aktualisierte Hostadresse.
- `__init__.py`: idempotentes async_setup, async_setup_entry und async_unload_entry; bis zur Implementierung des Polling-Coordinators werden **keine Sensorplattformen aktiviert**.
- `strings.json` und `translations/de.json` / `en.json`: Konfigurationsdialog und Verbindungsfehler.

## Nachgewiesene Hardware/API-Basis

`GET /api/v1/network` liefert bereits ein `mac`-Feld. Ein rein lesender Zugriff auf die aktuelle Board-Firmware bestaetigte dies am 2026-12-07. Geraeteidentitaet ist deshalb schon vor mDNS verfuegbar. Der eigentliche Zeroconf-Advertiser auf dem RP2040 und die zugehoerige HA-Discovery bleiben Gegenstand von Roadmap-Aufgabe 7.

## Gepruefter Stand und Abgrenzung

Offline getestet:

- 29/29 `home-assistant/tests` (einschliesslich 13 Struktur-/Flow-/Lifecycle-Tests und 16 API-/Einheitstests).
- JSON-Schemas, Root-HACS-Pfad, deutsche und englische UI-Felder.
- Mock-Config-Flow: Erfolg, ungueltiger Host, fremdes Device, Offline-Fehler, stabile MAC bei IP-Wechsel.
- Einfacher Setup/Unload-Lebenszyklus ohne Background-Worker.
- Syntax-/Bytecodepruefung der Python-Dateien.

**Wichtig:** Die Tests benutzen minimale lokale Home-Assistant-/aiohttp-/Voluptuous-Stubs, nicht die laufende HA-Core-Runtime. Ein echter Import-, Config-Entry- und Neustarttest auf Home Assistant Core 2026.11.3 folgt in einem kontrollierten Testfenster (Roadmap-Aufgabe 9). Vor einer oeffentlichen HACS-Listung ist ausserdem die offizielle Home-Assistant-Brands-/Icon-Registrierung zu pruefen.

Offene Entwicklungsarbeiten:
1. REST-Poller, Timeout/Retry-Handling, Coordinator (Aufgabe 3).
2. Sensorplattform aus `home-assistant/measurement_schema.json` erzeugen und korrekte HA-Units/Statistics (Aufgabe 4).
3. Dynamische Slave-Registry und bidirektionales Energy-Dashboard (Aufgaben 5–6).
4. mDNS/Zeroconf-Discovery auf RP2040 und im Flow (Aufgabe 7).
5. Signiertes OTA ueber HA-GitHub-Update-Entity (Aufgabe 8).
6. Tests und Deployment in echte Home-Assistant-Installation ohne Beeintraechtigung bestehender Integrationen (Aufgabe 9), spaeter echte Hardwareabnahme (Aufgabe 10).

## Sicherheitsgrenzen

- Der Konfigurationsdialog fuehrt nur lesende GET-Requests auf der vom Nutzer angegebenen HTTP-Adresse aus. **Keine** Firmware-POSTs, kein Flash, keine LAN-Scans.
- Lokales HTTP hat **keine** TLS-Absicherung und setzt ein vertrauenswuerdiges Netzwerk voraus. Niemals Port 80 ueber das Internet exponieren.
- Die MAC ist eine Identifikationshilfe, **kein kryptografischer Echtheitsnachweis**. Fuer signierte OTA bleibt die Hardware-RSA-Pruefung unabhaengig.
- Private Home-Assistant-Tokens und OTA-Signierschluessel gehoeren nicht ins Public-Repository.
