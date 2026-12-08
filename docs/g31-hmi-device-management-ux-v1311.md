# G31 – HMI-Geräteverwaltung: Bedienbarkeit und Sicherheitsdialoge

**Firmware:** `EM-HA-FU-1.3.11-ota`

## Geprüftes Verhalten vor den Anpassungen

- Zählernamen waren im Eingabefeld auf `maxlength=39` begrenzt. Die Javascript-Validierung prüft **weniger als 40 UTF-8-Bytes**, also maximal 39 einfache ASCII-Zeichen, nicht neun Zeichen. Mehrbyte-Zeichen reduzieren die zulässige Zeichenanzahl.
- **Speichern** führte `update` für genau den Slot der betreffenden Tabellenzeile aus, nicht für alle Zähler.
- **Löschen** besaß bereits einen modalen Bestätigungsdialog mit Abbrechen, Escape und expliziter Bestätigung.
- **Werte neu laden** beim Netzwerk las nur Netzwerkeinstellungen neu ein; es fehlte eine getrennte gut sichtbare Aktion für das Nachladen der Zählerliste.

## Neue HMI-Führung

- Einheitlichere Abstände, Ausrichtung, Eingabefelder und responsive Raster für Zähler- und Netzwerkverwaltung.
- **Bestätigende Aktionen rechts**: Zeile speichern und Löschen rechts in der Tabelle, Hinzufügen rechts im Formular, Netzwerk übernehmen rechts neben Werte neu laden, Bestätigen rechts im Löschdialog.
- Klarer Wortlaut **„Zeile speichern“**, nur für den entsprechenden Zähler. Der Speichern-Button bleibt deaktiviert, solange seine Zeile unverändert ist. Eine geänderte Zeile wird dezent hervorgehoben.
- **„Zählerliste neu laden“** als eigener Button rechts oben in der Geräteverwaltung. Bei nicht gespeicherten Zeilen erscheint eine Bestätigung, bevor Änderungen verworfen werden.
- Polling verwirft nicht automatisch ungespeicherte Formulareingaben, wenn die Konfigurationsrevision von außen wechselt.
- **Löschen** erfordert unverändert einen Bestätigungsdialog mit Zählername und Slave-ID. Abbrechen hat keinen schreibenden Effekt.
- Lokalisierte Hinweise für Name **1–39 UTF-8-Bytes** und Modbus **Slave-ID 1–247**.
- Die Weboberfläche bleibt Deutsch/Englisch; JSON-API, Register-Mapping, Modbus-Erfassung, OTA und Home-Assistant-Integration ändern sich nicht.

## Prüfschritte

- Firmware-Regression inkl. HMI und Branding, Home-Assistant-Tests, Release-Tests.
- JavaScript-Syntax `node --check` und PlatformIO `ota_lab`-Build mit Flash-Layout-Guard.
- Signiertes OTA auf den bereits autorisierten Testcontroller unter `192.168.5.200` nach Backup und Recovery-Preflight; danach Seiteninhalt, Firmwareversion, Konfigurationsrevision und Modbus-Messwerte prüfen.

**Abgrenzung:** Keine Zähler werden zu Testzwecken angelegt, gespeichert oder gelöscht. Die destruktiven Pfade werden per Regressionstest und Quellinspektion geprüft.

- Echte Chrome-Headless-DOM-Probe mit vorbereiteten nur lesenden API-Fixtures: vier Zählerzeilen werden gerendert, Speichern zunächst deaktiviert, durch Änderung aktiviert, Löschen zeigt Modal, Abbrechen schließt ohne Write, Neuladen verwirft Änderungen nur nach Bestätigung (**PASS**). Wiederholbar mit irmware/tools/hmi_dom_smoke.py und lokalem Chrome.
