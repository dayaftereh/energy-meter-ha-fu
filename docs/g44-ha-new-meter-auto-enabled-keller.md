# G44 – Neue Keller-Zähler M7/M8 in Home Assistant automatisch aktivieren

Datum: 2026-12-10. Gateway: 192.168.178.203.

## Beobachtung und Ursache

Gateway-Konfiguration mit acht Slots: M1 HWR, M2 Trockner, M3 Waschmaschine, M4 Kochen 2 (Slave 5, WS100), M5 Kochen 3 (Slave 6, WS100), M6 Spülmaschine (Slave 7, WS100), M7 Kühlschrank (Slave 9, DAC1100 V2), M8 Ofen (Slave 10, DAC1100 V2).

M7 und M8 wurden mit allen neun Entitäten je Gerät korrekt angelegt, aber im Home-Assistant-Entitätenregister stand `disabled_by: integration`. M6 (WS100) war bereits aktiviert. Ursache: `SensorEntityDescription.entity_registry_enabled_default=verification != provisional` setzte DAC-Kandidaten systematisch auf deaktiviert. Dieser Default war trotz abgeschlossener funktionaler Richtungsprüfung G26/G43 erhalten geblieben.

## Umsetzung

- Integration `0.3.1 → 0.3.2`, in `sensor.py` `entity_registry_enabled_default=True` für alle aufgenommenen Zähler-Messfelder. Die individuellen `verification: provisional`-Kennzeichnungen für nicht vollständig metrologisch geprüfte Messwerte bleiben erhalten; dies betrifft nur die Sichtbarkeit, nicht die metrologische Freigabe.
- Durch Home-Assistant-WebSocket `config/entity_registry/update` bei 18 bereits angelegten M7/M8-Entitäten `disabled_by=null` gesetzt. Andere Entitäten nicht verändert.
- `ha core check` und Home-Assistant-Core-Neustart nach Deployment; erneuter Neustart nach Aktivierung, um zuvor deaktivierte Entitäten tatsächlich zu instanziieren.
- Testregression `67/67` bestanden.

## Tatsächliche Live-Abnahme

Home-Assistant-API `GET /api/states` nach Neustart:

| Slot | Benennung | Numerische Werte | unavailable/unknown |
|---|---|---:|---:|
| M1 | HWR | 9/9 | 0 |
| M2 | Trockner | 9/9 | 0 |
| M3 | Waschmaschine | 9/9 | 0 |
| M4 | Kochen 2 | 9/9 | 0 |
| M5 | Kochen 3 | 9/9 | 0 |
| M6 | Spülmaschine | 9/9 | 0 |
| M7 | Kühlschrank | 9/9 | 0 |
| M8 | Ofen | 9/9 | 0 |

**72/72 aktive numerische Messsensoren, 0 unavailable.** Die korrekte Unterscheidung ist Slot M7/M8 versus Modbus-Slave 9/10. Die bestehenden Entitäts-IDs bleiben stabil. Firmware wurde nicht geflasht.

## Folge

Bei später ergänzten DAC1100-V2-Slaves sollten die neun unterstützten Sensoren direkt aktiviert angelegt werden; die Erreichbarkeit und gültige Werte müssen weiterhin beim Hinzufügen überprüft werden. Die Eigenschaft `state_class: total_increasing` für Import und Export aus G42 bleibt erhalten.
