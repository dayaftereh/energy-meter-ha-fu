# G29 – DAC1100 V2: Neutrale Messwertbeschriftungen (V1.3.8)

**Datum:** 07.12.2026.

Der Benutzer wünscht in der integrierten Energy-Meter-Weboberfläche unter **Messwerte** für DAC1100-V2-Slaves die gleichen schlichten Messwertbezeichnungen wie bei WS100. Zusätze wie **(vorläufig)**, **(Richtung geprüft)** und **(ohne Richtung)** sowie der Kartenhinweis „Richtung geprüft; übrige Werte vorläufig“ werden aus der **Anzeige** entfernt.

## Neue DAC-Anzeigen

| Deutsch | Englisch |
|---|---|
| Spannung | Voltage |
| Strom | Current |
| Wirkleistung | Active power |
| Blindleistung | Reactive power |
| Scheinleistung | Apparent power |
| Leistungsfaktor | Power factor |
| Netzfrequenz | Frequency |
| Energiebezug | Energy import |
| Energieeinspeisung | Energy export |

**Wichtig: Nur optische / I18N-Änderung.** Das Messregister `current_candidate_a` bleibt ein positiver Strombetrag, auch wenn die Wirkleistung negativ ist. Die API-Feldnamen inklusive `_candidate`, alle Registeradressen und die technische JSON-`verification`-Bewertung bleiben **unverändert**. Insbesondere wird keine zusätzliche negative Strommessung erfunden oder HA-Energiestatistik freigeschaltet. Geprüfte Import-/Exportrichtung siehe G26; darüber hinaus ist keine kalibrierte vollständige Genauigkeitsfreigabe dokumentiert.

## Prüfung und Firmware

- Firmware-Quellversion: `EM-HA-FU-1.3.8-ota`.
- Firmwaretests: 5/5 PASS; HA-Offline-Tests: 58/58 PASS; GitHub-Release-Tests: 12/12 PASS.
- JavaScript-Syntax `node --check`: PASS.
- PlatformIO `ota_lab`: SUCCESS; Konfigurations-Flash-Layout-Guard: PASS.
- Neue Firmwareversion wird per USB auf das Gateway `192.168.5.200` übertragen und dort per REST-API und HTTP-Seiteninhalt geprüft.
- Quell- und Messwert-Funktion sind identisch zur V1.3.7; nur Webbezeichnungen und Versionskennung ändern sich.
