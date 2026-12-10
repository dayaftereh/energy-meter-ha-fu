# G45 – Mobile HMI: sporadisch „Nicht verbunden“ trotz gesunder Messwerte

Datum: 2026-12-10. Keller-Gateway `192.168.178.203`. Basis-Firmware `EM-HA-FU-1.3.12-ota`.

## Nutzerbeobachtung

Im Smartphone-Browser meldete die native HMI wiederholt „Nicht verbunden“. Unter „Geräteverwaltung“ funktionierte „Geräte laden“ häufig besser; nach einem Speichervorgang erschienen Messwerte sofort. Home Assistant zeigte währenddessen alle Messwerte ohne Störung.

## Diagnose

Firmware-HTML/JavaScript `firmware/src/main.cpp`: Die ursprüngliche HMI startete **alle zehn Sekunden gleichzeitig** drei nicht-gecachte API-Aufrufe `/api/v1/devices`, `/api/v1/measurements` und `/api/v1/config` mit **5,5 s Timeout**. Die `Promise.all`-Fehlerbehandlung setzte den gesamten HMI-Status sofort auf `offline`, wenn auch nur **eine** dieser Anfragen scheiterte. Ein zeitweise langsamer Konfigurationsabruf auf dem Mobilgerät konnte daher eine vermeintlich unterbrochene Messverbindung auslösen.

Vom LLO Desktop Agent reproduzierte parallele API-Proben mit acht konfigurierten Slaves: 10/10 Runden erfolgreich, Antwortzeiten je Endpunkt ca. 0,3–1,9 Sekunden. Dies zeigt, dass das Gateway auf dem Prüfhost grundsätzlich antwortet, aber keine tatsächliche Smartphone-WLAN-Messung und keinen exakt reproduzierten Timeout.

## Änderung in Firmware v1.3.13

- `/api/v1/measurements` dient als primärer Live-Verbindungsnachweis und wird weiterhin höchstens einmal pro 10 Sekunden angefragt.
- Geräteliste und Konfiguration sind separate Verwaltungsdaten. Sie werden bei Erstkontakt, bei einer Konfigurationsänderung, bei Rückkehr zum Tab beziehungsweise ungefähr **alle 60 Sekunden** aktualisiert. Der Normalbetrieb erzeugt daher **nur einen HTTP-Abruf je Zyklus** statt drei.
- Fehlende/fehlerhafte Verwaltungsantworten überschreiben den Live-Status nicht mit `offline`, sofern die Messwerte erfolgreich sind und bekannte Bestandsdaten vorliegen. Verwaltungsfehler werden unabhängig behandelt.
- Bei Messwertfehlern wird nach einem oder zwei Fehlschlägen vorübergehend `stale` angezeigt und erst **nach drei aufeinanderfolgenden Fehlschlägen** `offline`. Beim nächsten erfolgreichen Abruf wird der Live-Zustand automatisch wiederhergestellt.
- Die JS-Abfragefrist wurde von 5,5 auf 8 Sekunden erhöht. Mobile `visibilitychange` und `pageshow` triggern eine schnelle Wiederaufnahme und Inventaraktualisierung.
- Keine Änderung am RS485/Modbus-Polling, an Registerzuordnungen, Zählerkonfiguration, Flashlayout oder HA-Integration.

## Tests

- Direkte Gateway-GET-API-Probe am Desktop 10/10 pro Geräte-, Mess- und Konfigurations-Endpunkt erfolgreich (keine Browser-/Mobilfunk-Simulation).
- Node-JavaScript-Syntaxprüfung der extrahierten HTML-HMI bestanden.
- `firmware/tests/hmi_mobile_tick_regression.js`: drei Szenarien bestanden: Verwaltungsfehler trotz gesunder Live-Messung; nur Messwert-GETs bei stabilem Polling; erst nach drei sukzessiven Messfehlern offline.
- PlatformIO `ota_lab` Build PASS; `FLASH_LAYOUT PASS` sowie `OTA_LAB_LAYOUT PASS`; Imagegröße 201192 Bytes. Signiertes RSA-2048/SHA256-OTA-Paket `releases/energy-meter-ha-fu-v1.3.13-ota.ota` erzeugt.
- Live-Smartphone-Abnahme **noch offen**; diese kann nach dem manuellen Home-Assistant-Installieren des Releases durchgeführt werden.

## Inbetriebnahme

Die Firmware v1.3.13 wird als reguläres signiertes GitHub-Release bereitgestellt und soll in der HA-Update-Entität als manuelles Update gegenüber installierter v1.3.12 erscheinen. **Keine automatische Installation, kein heimlicher Flash.** Nach Installation HMI im Handy neu laden, „Messwerte“ öffnen, ohne „Geräte laden“ einen stabilen Status beobachten; zusätzlich nach Bildschirm-Aus/An oder Appwechsel prüfen. HA-Sensoren sollten durchgängig verfügbar bleiben.

## Risikohinweis

Der zugrunde liegende Gateway-HTTP-Server ist ressourcenbeschränkt. Ein erneuter Verbindungsfehler auf dem Smartphone kann auch an WLAN-Roaming, Browser-Netzwerkzustand oder tatsächlicher Serverlast liegen. Diese Änderung behebt die durch den JS-Statusalgorithmus nachgewiesene Fehlklassifikation und reduziert die HTTP-Last, aber ersetzt keinen Live-Mobilgerätetest.
