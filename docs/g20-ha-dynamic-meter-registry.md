# G20 – Dynamische Home-Assistant-Zaehlerslots (Roadmap-Aufgabe 5)

**Stand:** 2026-12-07; nur im Produktrepository entwickelt, **nicht** auf Home Assistant installiert.

## Implementiert

- Die bestehende Sensorplattform `custom_components/energy_meter_ha_fu/sensor.py` besitzt nun einen `MeterSensorRegistry`, der auf Coordinator-Updates reagiert, ohne Home Assistant neu zu starten.
- Aus `/api/v1/devices` und dem gueltigen letzten `/api/v1/measurements`-Snapshot werden aktive Slot-/Feld-Kombinationen ermittelt. **Maximal 32 Slaves** bleiben durch den Client und die Firmware begrenzt.
- Bei neu hinzugefuegten und aktivierten Slots werden automatisch neue Sensor-Entities registriert; entfernte oder deaktivierte Slots werden aus dem aktiven Runtime-Set geloest. Der HA-Entity-Registry-Datensatz wird **nicht destruktiv geloescht**, um Benutzeranpassungen und `unique_id` fuer spaetere Wiederanmeldung zu bewahren.
- Jede Entity besitzt eine stabile `unique_id` aus **Gateway-MAC, Slot und Feld**; eine Aenderung von DHCP-IP und sichtbarem Namen erzeugt keine neue eindeutige Entity-ID.
- Das Hauptgeraet Energy Meter RP2040/W5500 wird im HA-`device_registry` mit eigener stabiler MAC-Kennung erzeugt; Slave-Geraete referenzieren es ueber `via_device`.
- Die Feldzuordnung blockiert alte Messwert-Caches, die nicht zur aktuellen `slave_id` oder zum aktuellen Treibertyp passen. Fehlende, geloeschte und deaktivierte Slots liefern keine angeblich gueltigen Messwerte.
- Reconcile-Aufrufe werden via `asyncio.Lock` serialisiert. `ConfigEntry.async_on_unload` uebernimmt das Abmelden des Coordinator-Listeners. Fehlgeschlagene Coordinator-Abrufe bewirken keine Registry-Zerstoerung.
- Die Zaehlerliste wird weiterhin nach den bestehenden REST-Coordinator-Regeln aktualisiert: Messwerte nominell alle **15 s**, Inventar alle vier erfolgreichen Aktualisierungen (ca. **60 s**).

## Grenzen

- Der HA-Sensor-EntityRegistry-Datensatz bleibt bei Slot-Entfernung absichtlich erhalten; er wird nur aus dem aktiven Runtime-Set entfernt. Ein spaeteres physisches Wiederanmelden benutzt dieselbe `unique_id`.
- UI-Namen werden an der laufenden Entity aktualisiert; die HA-EntityRegistry respektiert explizite Benutzerumbenennungen. Ein vollstaendiger produktiver HA-Core-Registry-Test ist **noch offen** (Roadmap-Aufgabe 9).
- MAC-Adressen sind stabile Identifikatoren, keine Authentifizierung; die Gateway-MAC muss fuer gleiche Hardware und ueber DHCP-Wechsel konstant sein.
- Der **DAC1100 V2** ist weiterhin vorlaeufig: seine Energie-Kandidaten sind weder als freigegebene `total_increasing`-Zaehler noch als Energiestatistik freigeschaltet. Eine negative Energie-/Stromrichtung darf erst nach gesonderten realen Zaehler-/Registertests freigegeben werden.
- Es wurden **keine** Dateien im privaten Projekt `homeassistant` geaendert. Kein Deploy, kein HA-Neustart, kein RP2040-Flash, keine Konfigurationsaenderung.

## Offline-Tests

`python -m unittest discover -s home-assistant/tests -p "test_*.py"`: **49/49 PASS**.

Zusaetzlich zum bisherigen Sensor-/API-Vertrag: dynamisches Hinzufuegen eines fuenften Zaehlers, Entfernen und Deaktivieren eines Slots, Aenderung einer Slave-Adresse, Stabilitaet von `unique_id` und IP-unabhaengige Eltern-/Kindgeraetezuordnung; Skalierung auf **32 Slaves mit 288 eindeutigen Sensoren** (bei neun Messfeldern pro WS100). Der echte HA-Core-Runtime-Test bleibt Aufgabe 9.

**Nächster Schritt:** Roadmap-Aufgabe 6 (bidirektionale kWh-Energiesensoren kontrollieren, unvalidierte negative Richtung weiterhin gesperrt), danach Zeroconf/mDNS und GitHub-Update-Entitaet; alles **vor** einer spaeteren Installation.
