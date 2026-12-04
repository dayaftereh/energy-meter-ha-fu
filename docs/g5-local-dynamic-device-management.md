# G5 Lokale Geräteverwaltung V0.9.2 – Realhardware-Abnahme 2026-12-04

## Benutzeranforderung
- Kein USB-Freischaltcode oder Login vor jeder Änderung, solange das Gateway ausschließlich im vertrauenswürdigen lokalen Netz betrieben wird.
- Im Webinterface jederzeit Zähler anlegen, bearbeiten, speichern und löschen, mit frei wählbarer eindeutiger Modbus-Slave-ID (1..247).
- Das angeschlossene DAC-Modell heißt **DAC1100 V2**, nicht V3. V3 war eine fehlerhafte Modellzuordnung; die genaue Herstellerregistertabelle ist weiterhin nicht gesichert.
- 10-Sekunden-Polling als schonender Standard, dauerhaft MASTER.

## Implementiert
- **Firmware EM-HA-FU-0.9.2**, RP2040 UID `E462644007344333`.
- Gerätetabelle jetzt 32 Slots statt vier, aktiv durch `id!=0`; unbenutzte Slots werden nicht abgefragt. Slotnummer bleibt als stabiler device_id-Identifier (m1 ... m32) auch nach Löschung eines anderen Geräts erhalten. Slave-IDs dürfen 1..247 sein, aber nicht doppelt vorkommen. 32 sind eine technische Obergrenze des aktuellen Builds, **kein unbegrenzter Speicher**.
- Die Weboberfläche `http://192.168.5.200/` hat nun „Zähler hinzufügen“, pro Zeile „Speichern“ und „Löschen“ mit Bestätigung. Änderung von Anzeigename, Slave-ID und Gerätetyp ohne USB-PIN. Änderung einer Slave-ID ändert **nicht** die am physischen Zähler eingestellte Adresse.
- `POST /api/v1/config` akzeptiert über einen einzigen lokalen Endpunkt `add\n<slave>\n<ws|dac>\n<name>`, `update\n<slot>\n<slave>\n<ws|dac>\n<name>`, `delete\n<slot>`. Das HTTP-Gerät prüft einen passenden `Origin`-Header (wenn vorhanden), verlangt `X-Local-Config: 1` und schaltet CORS **nicht** frei, um unbeabsichtigte Cross-Origin-Browseranfragen zu begrenzen. **Es gibt bewusst keine Benutzerauthentisierung; ein anderer Host im selben LAN mit API-Zugriff kann Konfiguration ändern.** Niemals über Portfreigabe/VPN ohne weitere Sicherung offenlegen. HTTP ist unverschlüsselt.
- Validierung: gültige Operationen, Slot, 1..247, Modelltype, UTF-8-Kurzname bis 39 Bytes, keine Duplikate; zu lange/fehlerhafte/unerwartete Header werden abgewiesen. Fehlende benutzerspezifische Header und doppelte Slave-ID => 403. Nach Änderung Pausieren nur während Flashspeicherung, dann automatisches Wiederanlaufen, bei Fehler RAM-Rollback.
- Bei reiner Namensänderung bleibt der aktuelle Messwertcache erhalten. Bei Typ-/ID-Wechsel wird der betroffene Cache invalidiert. Bei Löschung wird nur dessen Slot deaktiviert. Wenn ein Slave nicht antwortet: 10 s, 30 s, 60 s progressiver Backoff, statt sämtliche übrigen Zähler wiederholt zu blockieren.
- EEPROM-Konfigurationsschema 2 speichert 32 Slots mit CRC32 und Revisionsnummer im vorhandenen 4 KiB Emulationsbereich. Konfiguration Schema 1 mit vier Slots wird automatisch in RAM übernommen und beim nächsten Speichern zu Schema 2 migriert. Flash wird nur bei Benutzereingriff geschrieben, nicht bei Messwertaktualisierung.
- **Wichtig:** Das ist kein stromausfallsicheres A/B-Flashverfahren, da aktuell ein EEPROM-Emulationssektor eingesetzt wird. Stromausfall während `EEPROM.commit()` kann den letzten Stand zerstören. Für Produktfreigabe Dual-Bank/atomare Speicherung + Power-Cut-Tests nacharbeiten.

## DAC1100 V2
- Anzeige und `driver_type` sind von V3 auf `dac1100_v2_candidate` korrigiert, beide Geräte behalten je neun bekannte Kandidaten-Felder. Der Modellname ist eine Korrektur des Nutzers, keine neue Sichtprüfung des zuvor übermittelten Bildes.
- Detaillierte Dokumentation: `docs/g1-dac1100-v2-driver.md`. Strom/Leistungs-/Energie-Register weiterhin unter Last zu vergleichen, sonst keine metrologische Freigabe und kein bilanzfähiger Energieverbrauch.

## Live-Test – Web und Flash
1. Alter Firmwarestand `V0.8.0` hatte Konfigurationsrevision 5 und vier aktive Geräte; mit V0.9.0 per Picotool Flash-Verifikation PASS aktualisiert und **Schema-1-Konfiguration verlustfrei übernommen**, Browser zeigte `schema_version=2`, `max_devices=32`, 4 aktiv mit ursprünglichen IDs/Namen.
2. Im Chrome über den echten W5500 `Test Küche V2` als Slave-ID 17 in Slot 5 hinzugefügt: HTTP 200, revision 6, 5 aktive Geräte. Anschließend über den Löschen-Button entfernt: HTTP 200, Revision 7, 4 aktive Geräte. Nach RP2040-Reboot waren die vier ursprünglichen IDs/Namen und Revision 7 wieder vorhanden.
3. Ohne `X-Local-Config` versuchte Konfigurationsänderung => HTTP 403 `request_rejected`; ID-2-Duplikat bei `add` => HTTP 403 `duplicate`; Revision unverändert.
4. Über echtes Webformular Slot 1 zu „Küche Zähler“ umbenannt => Revision 10. Wieder „WS100-1“ => Revision 11. UTF-8-Umlaute und Speicherung erfolgreich.
5. Als bewusst nicht erreichbarer Slave 17 wurde ein Offline-Fall nach G2-Backoff getestet: nach ca. 39 s ID17 0 erfolgreiche Reads/3 Fehler; IDs 1/2 je 28 OK/0 Fehler, IDs 3/4 je 28/26 OK/0 Fehler. Der fehlende Slave unterbricht die übrigen nicht; danach wieder gelöscht. Revision letztlich 11, 4 normale Geräte.
6. Finale Firmware V0.9.2 gebaut und auf UID `E462644007344333` mit picotool geladen und verifiziert PASS. Chrome: Firmware V0.9.2, DHCP IP 192.168.5.200, Polling aktiv, Konfigschema 2, Revision 11, 4 aktive Zähler, max 32, V2-Typbezeichnungen; alle 4 Messkarten mit 9 Feldern.

## Noch offen
- **DAC1100 V2**: Strom/Wirkleistung/Blindleistung/PF/Energiebezug/Einspeisung mit bekanntem Verbraucher und Zählerdisplay vergleichen, exakte V2-Registerdokumentation suchen.
- **Persistenz**: Zwei unabhängige Flash-Bänke und Recovery unter Stromunterbrechung; optional Export/Import/Backup von Einstellungen.
- **Skalierung**: 32 Geräte sind konfigurierbar, aber bei 9600 Baud kann die tatsächliche Abfragedauer mit vielen aktiven Zählern **deutlich länger als 10 s** ausfallen; ein Belastungs- und Fairness-Test ist für >4 physische Slaves offen.
- **Sicherheit**: Bei Betrieb außerhalb eines isolierten vertraulichen LAN: Benutzeranmeldung/TLS oder anderer Zugriffsschutz erforderlich.
- WebSocket und Home Assistant, Core1-Entkopplung, längerfristiger LAN-/RTU-Stabilitätstest.

## DAC1100 V2 Lasttest vorbereitet
Das lesende Skript `tools/dac_v2_load_test.py` speichert Messwerte von Slave 3 und 4 im CSV-Format; im LLO Desktop Agent aus dem Repository mit `C:\Users\LLO\.platformio\penv\Scripts\python.exe tools\dac_v2_load_test.py --duration 180 --interval 10` starten. Ein kurzer Testlauf mit 1s/1s erzeugte vier CSV-Zeilen von beiden Zählern ohne Kommunikationsfehler. Die neun DAC-Felder bleiben bis zum Vergleich mit einer sicher angeschlossenen bekannten Last und dem physischen Display **Kandidatenwerte**. Das Skript schaltet keine Lasten und sendet keine Modbus-Schreibbefehle; Ausgabe in ignoriertem Verzeichnis `tools/output/`.
