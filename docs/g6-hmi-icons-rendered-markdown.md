# G6 HMI-Nachbearbeitung – V1.1.1, 2026-12-04

## Benutzerwunsch
- Im API-/Dokumentations-Tab das vom RP2040 bereitgestellte Markdown als gegliedertes HTML mit Überschriften, Tabellen und Codebeispielen anzeigen; unveränderten Markdown-Download behalten.
- Aktionen in der Geräteverwaltung mit klaren Symbolen versehen: Diskette für Speichern, Papierkorb für Löschen, Plus für Hinzufügen.
- Bestehendes Design, DE/EN, eigene Löschbestätigung und laufenden Modbusbetrieb erhalten.

## Umsetzung
- `web/index.html`: kompakter, unabhängiger Markdown-Renderer für die tatsächlich in `docs/api-v1.md` verwendeten Blöcke (Überschriften, Tabelle, Listen, Codeblöcke, Paragraphen). Der Renderer escaped Quelltext vor Formatierung, akzeptiert kein rohes HTML und benötigt keine externe Bibliothek oder CDN.
- Vorschau verwendet jetzt `div#api-md.md-view` statt eines `pre`-Elements; eigene Tabellen- und Codeformatierung, weiterhin scrollbar.
- Unveränderte native Firmware-Route `GET /api/v1/docs.md` für Agenten und Markdown-Download; API-Messwerte und REST-Vertrag unverändert.
- SVG-Symbole als eingebettete Strichzeichnungen im Browsercode, kein Font-Download: Save, Delete und Add, einschließlich rotem Löschbutton im eigenen Modal.
- Sprachwechsel übersetzt Button-Beschriftung und erhält API-Dokumentation, auch wenn sie bereits geladen ist.
- Keine Änderungen an Geräten, Modbus-Abfrage, Flash-Konfigurationsschema oder Treibern.

## Build, Flash und Browser-Hardwaretest
- PlatformIO Build V1.1.1 `SUCCESS`, automatisch `FLASH_LAYOUT PASS`: BIN 133424 Bytes, Bank0 0xFFE000, Bank1 0xFFF000.
- RP2040 mit eindeutiger USB-UID `E462644007344333` identifiziert, `picotool load -v -x` inklusive Flash-Verifikation PASS.
- Direkt nach Neustart W5500 LINK UP, 100 Mbit/s Full Duplex; erster DHCP-Versuch NO_LEASE; erneuter manueller Versuch `net` PASS, IP 192.168.5.200, HTTP wieder erreichbar. Das verzögerte DHCP ist separat zu beobachten.
- Chrome auf LLO Desktop Agent gegen echten `http://192.168.5.200/`: Firmware `EM-HA-FU-1.1.1`, vier Messkarten, vier Konfigurationseinträge, vier Speicher- und vier Papierkorb-Symbole sowie Plus-Icon und Löschmodal-Icon nachgewiesen. A/B-Konfigrevision 20 unverändert, Polling aktiv.
- API-Tab: echtes `GET /api/v1/docs.md`, HTML-Vorschau mit sechs Überschriften, einer Tabelle und fünf Codeblöcken; kein sichtbarer Roh-Markdown-Anfang. Markdown-Link weiterhin `/api/v1/docs.md`.
- Umschalten DE -> EN -> DE: Anzeige „API & documentation“ in Englisch, Icon und bereits geladene Markdown-Vorschau bleiben erhalten.
- Eigene Löschbestätigung geöffnet und mit Abbrechen geschlossen. Es wurde **kein** Zähler gelöscht oder hinzugefügt.

## Offen
- DHCP beim Boot hatte zunächst keine Lease; automatisches Retry nach 60 Sekunden existiert, aber Nachweis reproduzierbarer DHCP-Stabilität unter diversen Bootzeiten steht noch aus.
- Vollständige Accessibility-/Mobile-Screenreader-Abnahme noch offen.
- WebSocket/Home Assistant sowie DAC1100-V2-Lastvalidierung nicht Teil dieses UI-Updates.
