# G46 – Gateway-Verbindung als Home-Assistant-Alert-Entität

Datum: 2026-12-10. Gateway: Energy Meter Keller (192.168.178.203).

## Ziel

Ein eigenständiger, auswertbarer Kommunikationsstatus für das Gateway soll es ermöglichen, bei Ausfall der Energiezähler-Gateway-Kommunikation einen Alarm auszulösen. Dafür dürfen **keine zusätzlichen Modbus-RTU-Anfragen** und möglichst keine zusätzlichen HTTP-Anfragen entstehen. Die Firmware v1.3.13 bleibt bis zur manuellen Installation unangetastet.

## Lösung: HA-Integration 0.3.3

Neues Modul `custom_components/energy_meter_ha_fu/binary_sensor.py`:

- Entität: `binary_sensor.flur_keller_energy_meter_keller_gateway_verbindung`.
- `device_class: connectivity`, Diagnosekategorie, verknüpft mit dem bestehenden Gateway-Gerät.
- `on` bedeutet: Der letzte gemeinsame DataUpdateCoordinator-Abruf des Gateways war erfolgreich.
- `off` bedeutet: Ein geplanter Gateway-Abruf war nicht erfolgreich.
- `available = True` unabhängig vom Abfrageerfolg: Das Diagnoseobjekt selbst bleibt bei einem Gateway-Ausfall verfügbar. Die Messsensoren dürfen dagegen `unavailable` werden.
- Polling wie bisher: normalerweise alle 15 Sekunden, bei Fehlern auf maximal 120 Sekunden verzögerter Retry; **kein neues Polling**.
- Die Entität wird beim Initialisieren der Integration angelegt. Bei vollständigem Gateway-Ausfall bereits **während einer erstmaligen Neuinstallation** greift weiter die Wiederholungslogik des Integrations-Setups; die Entität existiert erst nach der ersten erfolgreichen Einrichtung.
- HA-Konfiguration aktualisiert: `__init__.py` lädt `binary_sensor` neben `sensor` und `update`; Strings/Übersetzungen DE und EN ergänzt; Integrationsversion 0.3.3.

## Live-Abnahme

- Home Assistant `ha core check` bestanden und Home Assistant Core neu gestartet.
- `GET /api/states` zeigt `binary_sensor.flur_keller_energy_meter_keller_gateway_verbindung` mit `state=on`, `device_class=connectivity`, `friendly_name=Energy Meter Keller Gateway-Verbindung`.
- Offline-/Wiederverbindungsverhalten im automatisierten Coordinator-Mocktest überprüft: `on → off → on`, Diagnose-Entität durchgehend `available=True`.
- Keine absichtliche Unterbrechung der produktiven Gateway-Netzwerkverbindung und kein Flash.
- Bemerkung: Auf diesem Home Assistant existiert außerdem `binary_sensor.home_health_energy_meter_keller_problem` aus einer anderen Überwachung. Diese Entität wurde nicht verändert.

## Beispielalarm

Für eine Benachrichtigung nur bei anhaltender Störung (hier 2 Minuten):

```yaml
alias: Energy Meter Keller - Verbindung ausgefallen
triggers:
  - trigger: state
    entity_id: binary_sensor.flur_keller_energy_meter_keller_gateway_verbindung
    to: "off"
    for: "00:02:00"
actions:
  - action: persistent_notification.create
    data:
      title: "Energy Meter Keller nicht erreichbar"
      message: "Die Kommunikation zum Energy-Meter-Gateway ist seit mindestens zwei Minuten gestört."
mode: single
```

Die Aktion `persistent_notification.create` ist nur eine lokale Home-Assistant-Meldung. Für Push-Benachrichtigungen kann stattdessen eine konfigurierte `notify.mobile_app_...`-Aktion verwendet werden; kein Zielgerät/Notify-Service wurde automatisch eingerichtet.

Optional als Gegenmeldung einen zweiten Trigger `to: "on"` anlegen. Wird Home Assistant selbst nicht ausgeführt oder hat es keine Verbindung, kann diese HA-interne Überwachung keinen unabhängigen externen Alarm senden.

## Schlussfolgerung

Die neue Diagnose-Entität liefert eine unmittelbar nutzbare Quelle für den Automations-/Alarmbereich, ohne die bestehende Meter-Abfragefrequenz zu erhöhen. **Ungeplante tatsächliche Netzwerkunterbrechungen wurden nicht im Produktivbetrieb provoziert**; ein kontrollierter Ausfalltest kann gesondert erfolgen.
