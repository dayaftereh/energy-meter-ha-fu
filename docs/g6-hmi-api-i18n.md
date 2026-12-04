# HMI G6 – Tabs, i18n und native API-Dokumentation (2026-12-04)

## Live-Firmware und Ziel
- Firmware `EM-HA-FU-1.1.0`, RP2040 UID `E462644007344333`, per UID-verifiziertem Picotool Flash + Verify erfolgreich installiert.
- W5500 DHCP unter `http://192.168.5.200/`, Chrome auf LLO Desktop Agent (browser session `br-af0516c3e47bd19d`).
- Zähler: WS100-1943 Slaves 1+2, DAC1100 V2 Slaves 3+4. Alle vier unverändert aktiv, 10-s-Masterpolling.
- DAC Lasttest bewusst verschoben, keinerlei Modbus-Schreibbefehle/Elektroschalthandlungen.

## Neue Benutzeroberfläche
- Responsive HTML/CSS/JavaScript unter `web/index.html`, in Firmware eingebettet via `tools/embed_web.py`.
- Neue Navigation/Tabs **Messwerte**, **Geräteverwaltung**, **API & Dokumentation**. Beim Tabwechsel bleibt Messwertpolling unabhängig aktiv. ARIA-Tab-Rollen/hidden-Panels.
- Deutlich hervorgehobene Live-Verbindungsanzeige mit Pulssignal und Zuständen `connecting`, `live`, `offline`, einschließlich Laufzeit/Anzahl Zähler und automatischer Wiederholung alle zehn Sekunden.
- Deutsch/Englisch über Dropdown; Sprachauswahl im Browser gespeichert (localStorage, falls erlaubt), alle primären UI-Meldungen und Messwertnamen übersetzt. Technische JSON-Feldnamen sind unverändert. Browser-Test wechselte DE → EN → DE und behielt die API-Dokumentation.
- Löschbestätigung über eigenes Modal (`role=dialog`, Cancel/Remove) statt nativem `window.confirm`. Escape/Backdrop zum Abbrechen. Keine Browser-Alert-/Confirm-Nutzung.
- Bestehende Geräteverwaltung: beliebige eindeutige Slave-ID 1–247 bis 32 Slots, Felder editieren, hinzufügen, speichern, löschen; kein Login und kein USB-Code, da ausschließlich vertrauenswürdiges lokales Netz.
- Browser CRUD-Hardwaretest: Slave 17 `HMI TEMP TEST` hinzugefügt, A/B-Revision 19; eigener Modal-Dialog angezeigt, bestätigt und Slot 5 gelöscht, Revision 20. Danach wieder 4 Originalgeräte.

## API-Dokumentation
- `docs/api-v1.md`: API-v1-Verträge und Beispiele, GET/POST-Operationen, Bodyformat, Header `X-Local-Config: 1`, Fehlercodes, Messwertfelder, DAC-V2-Provisorium, Offline-Status, LAN-Sicherheit. Bezeichnet nicht vorhandene WebSocket/HA-Funktionen ausdrücklich als **noch nicht implementiert**.
- Native RP2040-Route `GET /api/v1/docs.md` liefert diese Markdown-Datei aus dem Firmware-Flash mit `Content-Type: text/markdown; charset=utf-8` und expliziter `Content-Length`, in 512-Byte-Bloecken wegen W5500-TX-FIFO.
- UI zeigt den vollständigen Markdown-Text direkt im API-Tab (monospace Vorschau) und bietet „Markdown öffnen“ / „Markdown herunterladen“ mit Dateiname `energy-meter-ha-fu-api.md`. Zum Skriptzugriff `curl http://192.168.5.200/api/v1/docs.md`.
- Reproduzierbare Quelle `tools/embed_docs.py`; bei Änderungen `tools/embed_web.py` und `tools/embed_docs.py` vor Build ausführen. 
- Native Chrome-Test `GET /api/v1/docs.md`: HTTP 200, MIME `text/markdown; charset=utf-8`, kompletter dokumentierter Text (ca. 5.2 kB); Vorschau >5 kB; Browser-Download-Link zeigt auf denselben Pfad. Keine Fehlermeldungen bei Sprachwechsel.

## Endprüfung
- Finaler PlatformIO Build erfolgreich. Flashlayout-Guard `FLASH_LAYOUT PASS: binary=129768B bank0=0xFFE000 bank1=0xFFF000`; A/B-Konfiguration und Modbus-Treiber unverändert.
- Picotool-Flash und Verifikation PASS für Ziel-UID. Browser nach Flash: Firmware `EM-HA-FU-1.1.0`, vier Messkarten, vier aktive Geräte, Konfigrevision 20, Polling aktiv, UTF-8.
- Keine offene Test-Slave-ID; alle Testkonfigurationen wieder entfernt. Bestehende A/B-Speicherung schützt Konfigurationsänderungen, echter physischer Power-Cut-Test bleibt offen.

## Offene Verbesserungen
- Komfort: lokalisierte API-Dokumentation oder optionale gerenderte Markdown-Darstellung, mobile/Screenreader-Endabnahme, anhaltender Browser-/DHCP-Soak.
- Firmware: WebSocket/HA, Skalierung 32 aktive Slaves bei 9600 Baud, DAC1100 V2 Lasttest, Stromausfalltest.
- Sicherheitsmodell weiterhin **trusted LAN, ohne Authentisierung/TLS** auf ausdrücklichen Benutzerwunsch; nicht ins Internet exponieren.
