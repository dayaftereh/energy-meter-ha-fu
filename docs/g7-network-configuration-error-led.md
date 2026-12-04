# G7 Ethernet-Einstellungen und Error-LED – Abnahme 2026-12-04

## Hardware und Release
- RP2040 UID `E462644007344333`, W5500 mit 16-MiB-NOR-Flash.
- Firmware **EM-HA-FU-1.2.1** kompiliert und via Picotool UID-kontrolliert, verifiziert geflasht.
- PlatformIO `FLASH_LAYOUT PASS`: 143064 Byte BIN; duale letzte 4-KiB-Konfigurationssektoren unverändert freigehalten.
- HTTP-Adresse nach Test unverändert `http://192.168.5.200/`, DHCP aktiviert. Der genaue aktuelle DHCP-Wert kann künftig wechseln.

## HMI
- Unter **Geräteverwaltung → Netzwerkeinstellungen** Auswahl zwischen DHCP und statischer IPv4, Felder für IP, Subnetzmaske, Gateway und DNS; angezeigte aktuelle IP und unveränderliche MAC.
- MAC wird beim Start aus der RP2040-Unique-ID abgeleitet: `02:40:07:34:43:33` (locally administered).
- Eintragungen werden vor Anwendung validiert (IPv4, contiguous Netzmaske, Host nicht Netz/Broadcast, Gateway im Subnetz, nichtleere DNS).
- Neue `GET /api/v1/network` Route: mode, mac, ip, mask, gateway, dns, link, dhcp_ok, config_revision und led_mode.
- `POST /api/v1/network` akzeptiert `dhcp` oder 5 zeilen für statische Adresse (`static\nIP\nmask\ngateway\ndns`); verlangt `X-Local-Config: 1` und Browser-Origin-Prüfung. Keine Anmeldung auf ausdrücklichen Nutzerwunsch für vertrauenswürdiges lokales Netz.
- Netzwerkkonfiguration ist zusammen mit den 32 Geräteslots im A/B-Flash gespeichert (Schema 3); bis dahin gespeicherte Schema-2-Konfiguration wird ohne Zählerverlust migriert. Erst inaktive Bank schreiben, validieren und Commitmarker setzen, dann IP nach ca. 2 Sekunden umstellen.
- **Sicherheit:** Das Gateway prüft nicht, ob eine gewünschte feste IPv4 bereits von einem anderen Gerät genutzt wird. Vorher reservieren. Eine abweichende feste IP kann die aktuelle Webseite unerreichbar machen. Notfall-Wiederherstellung direkt über physische USB-Konsole: `net dhcp reset`; bewusst kein Netzwerkauthentisierungssystem, keine Internet-Portfreigabe.

## Error-LED
- Aktive Low-LED D26/GP19. Firmware meldet `LED_MODE=` per USB `status` und `led_mode` über Netzwerk-API.
- HEALTHY: kurzer 100-ms-Impuls alle 3 Sekunden, sodass der Normalbetrieb auffällig wenig rot signalisiert.
- NETWORK: Doppelblitz alle 2 Sekunden nach 15 Sekunden ohne Netzwerk.
- RTU_ERRORS: Dreifachblitz nach Modbus-Abfragefehlern in letzten 30 Sekunden.
- RTU_NO_DATA: schnelles 200/200-ms-Blinken, falls nach 60 Sekunden noch kein erfolgreicher Modbuswert gelesen wurde.
- Modbus-Leseerfolge und Fehler aktualisieren die LED-Telemetrie; LED wechselt autonom ohne Browser. Software-Status `HEALTHY` im echten laufenden System und GP19-Pinsteuerung geprüft, **Blinkbild selbst ohne Kamera/Oszi nicht optisch vermessen**.

## Abnahmetests
1. Vor dem Flash: Release V1.1.1; vier Zähler (WS100 IDs 1/2, DAC1100 V2 IDs 3/4) und duale Configrevision 20 (Bank A 20, B 19) gesichert.
2. Build V1.2.0 mit erfolgreicher Kompilierung und Flashverifikation. Legacy-Schema-2-Bank wurde korrekt nach RAM geladen: Revision 20, vier Zähler, `dirty=1`. Der `CFG_AB`-Status zeigte zunächst beide alten Bänke als INVALID, weil die neue Schema-3-Validierung nicht das alte Schema zählt; die eigentliche Migrationsroutine erkannte die V2-Bänke korrekt und übernahm die Daten.
3. V1.2.1: bei unverändertem DHCP die noch ausstehende Migration per `POST /api/v1/network` mit `dhcp` abgeschlossen: Revision 21, Bank B gültig, 4 Zähler unverändert.
4. Zum risikoarmen IP-Test **dieselbe bereits zugewiesene IP** `192.168.5.200` als statische IP mit Maske `255.255.248.0`, Gateway `192.168.2.1`, DNS `192.168.3.11` gespeichert: HTTP 200, Revision 22, `NET_MODE=STATIC` und IP weiterhin .200, beide A/B-Bänke gültig (A 22/B 21). Keine unbestätigte fremde statische IP vergeben.
5. Über die Webseite/API wieder zu DHCP zurückgestellt: HTTP 200, Revision 23; Netzwerk nach ca. 2 Sekunden wieder DHCP PASS bei 192.168.5.200, beide Bänke gültig (B 23/A 22).
6. RP2040 neu gestartet, `cfg ab status` bestätigt Bank B Revision 23, Bank A Revision 22, vier ursprüngliche Zähler, NET_MODE DHCP, DHCP PASS, IP 192.168.5.200, ROLE MASTER.
7. Native Chrome HMI zeigt reale Werte inkl. MAC, net-mode DHCP, aktuelle IP; der Button „Netzwerk übernehmen“ bestätigte erfolgreich auch unveränderte DHCP-Einstellungen. `GET /api/v1/network` gab `LED_MODE=HEALTHY` zurück.
8. Erstes DHCP-Lease nach manchen früheren Reboots war sporadisch NO_LEASE; V1.2.1 wurde nach abschließendem Neustart auf Anhieb DHCP PASS beobachtet. Automatische Retry-Logik nach 60 Sekunden besteht weiter.

## Offen
- LEDs mit optischer Messung / erzeugtem Testfehler prüfen; optische Ausgabe lässt sich aus einem USB-Statusfeld allein nicht abschließend beweisen.
- DHCP-Recovery unter längerem Netzwerkkabel-/Switch-Link-Unterbruch, multihour Soak, Port-Security/IP-Konflikt-Test.
- Mögliche Netzwerk-Failsafe-Strategie bei falsch gesetzter statischer IP ohne lokalen USB-Zugang, optional zweite Discovery-Adresse.
- DAC V2 Lasttest weiter zurückgestellt; Home Assistant/WebSocket noch nicht enthalten.

## Release-Nachprüfung V1.2.3 und RTU-Recovery
Die finale Firmware V1.2.3 wurde über RP2040-UID E462644007344333 identifiziert, per Picotool verifiziert geflasht und im Chrome über die echte IP 192.168.5.200 getestet. GET /api/v1/network lieferte DHCP, MAC, IP, Gateway, DNS und led_mode; die HMI-Felder schalten zwischen DHCP (deaktiviert) und Static (editierbar) um, die API-Dokumentation enthält die neuen Endpunkte. Schema3-A/B Revision 23 (A22,B23), alle vier Geräte bestehen auch einen Boot-/Restore-Test. Der erste DHCP-Versuch schlug in einzelnen Bootläufen fehl; V1.2.3 versucht nach 10 Sekunden erneut, dann 60 Sekunden nach dem zweiten Fehlschlag.

Unmittelbar nach einem der letzten Reboots antworteten die vier Slaves zeitweilig nicht: 12 Poll-Timeouts, null Bytes, LED_MODE=RTU_NO_DATA. Ein gezielter rein lesender direkter FC04-Probe-Request an Slave 3 war danach sofort mit gültiger CRC erfolgreich (030404436B2847E22E); der normale Modbus-Scheduler erholte sich anschließend autonom: 16 weitere erfolgreiche zyklische Abfragen (je 4 pro Slave), keine weiteren Timeouts in diesem Beobachtungsfenster. Das zeigt, dass die Fehler-LED reale temporäre Busfehler wiedergibt. Ursache des kurzen Busstart-Problems nicht endgültig geklärt; keine Änderung an den angeschlossenen Zählern oder Lasten durchgeführt.
