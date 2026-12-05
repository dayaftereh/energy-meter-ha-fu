# Home Assistant – Energiezähler-Integration (geplant)

Dieser Ordner ist der zukünftige Platz für eine **native Home-Assistant-Custom-Integration** für RP2040/W5500 Energy Meter HA-FU. Der Nutzer wird im nächsten Schritt die vorhandene Home-Assistant-Umgebung und gewünschte Anbindung erklären. **Noch keine installierte oder fertige Integration.**

Vorläufige Architektur:
- `custom_components/energy_meter_ha_fu/`: spätere Home-Assistant-Integration (Config Flow, Koordinator, Messwert-Sensoren, Netzwerkdiagnose, ggf. Update-Entity).
- `tests/`: API-Mocks, Auth-/Signatur- und Upgrade-Protokolltests.
- `examples/ota_shell_command.yaml`: bisheriges Beispiel für manuell überwachte, signierte REST-Updates. Je nach Home-Assistant-Installation kann ein eigener Prozess oder Add-on erforderlich sein.

Die Netzwerk-REST-API und signierte OTA-Firmware werden unter `../firmware/` entwickelt; Gerätedokumentation unter `../docs/api-v1.md`. **Den privaten OTA-Signaturschlüssel niemals auf Home Assistant ablegen.**

Release-Prinzip: Komponenten separat versionieren (Firmware, Hardware RC-Stand, Home-Assistant-Integration), aber gemeinsam im Git-Monorepo testen und veröffentlichen. Bestehende Test-Firmware `EM-HA-FU-1.3.4-ota` bleibt ein Laborstand; vor Einbau ohne USB-Zugang fehlen Rollback- und Power-Cut-Tests.
