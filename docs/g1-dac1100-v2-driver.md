# G1 DAC1100 V2 – vollständiger Kandidaten-Messsatz, Live-Abnahme 2026-12-04

## Identifikation / Quellenlage
- Der Benutzer bezeichnet die beiden Zähler an Modbus-Slaves 3 und 4 als „DAC 1.1.0.0 V3“, plausibel DAC1100 V2. Die Firmware-Konfiguration für beide Slaves war zuvor als DAC1100 V2 / Kandidat angelegt.
- Öffentlich zugängliche Herstellerbeschreibungen von Zhejiang Xinghao führen die DAC1100-Serie mit bidirektionaler Energie, Spannung, Strom, Wirk-, Blind-/Scheinleistung, Leistungsfaktor, Frequenz sowie RS485/Modbus RTU (9600 8N1), enthalten jedoch **nicht** das vollständige DAC1100-V3-Registerprotokoll. Weitere Wattive DAC1100 V2-Bedienhinweise nennen explizit fehlende Registerdetails. Daher aktuell Modellname **DAC1100 V2 – Kandidatenprofil**.
- Quellen: https://xoca-energy.en.made-in-china.com/product/uxnRXfeKqEpC/China-Dac1100-Single-Phase-Modbus-RS485-DIN-Rail-Energy-Meter.html ; https://manuals.plus/asin/B0GC9PRV78 .
- Vergleichbares TAC1100-Protokoll motiviert die Adressen. **Keine Herstellerbestätigung**, dass DAC1100 V2 identische Einheit, Offset und Energie-Richtung aufweist. Kein Eingriff in Zählereinstellungen.

## Profil (FC04, 2 Holding/Input-Register pro Wert, big-endian IEEE754 FLOAT32)
| API-Feld | Registeradresse (dez / hex) | Gruppe | Verifizierung |
|---|---|---|---|
| voltage_candidate_v | 0 / 0x0000 | 0..15 | plausibel, 235V |
| current_candidate_a | 6 / 0x0006 | 0..15 | 0 ohne Last, unbestätigt |
| active_power_candidate_w | 12 / 0x000C | 0..15 | 0 ohne Last, unbestätigt |
| reactive_power_candidate_var | 18 / 0x0012 | 16..31 | 0 ohne Last, unbestätigt |
| apparent_power_candidate_va | 24 / 0x0018 | 16..31 | 0 ohne Last, unbestätigt |
| power_factor_candidate | 30 / 0x001E | 16..31 | 0 ohne Last, unbestätigt |
| frequency_candidate_hz | 48 / 0x0030 | 48..49 | plausibel, 49.95..50 Hz |
| energy_import_candidate_kwh | 1280 / 0x0500 | 1280..1283 | 0 ohne Last, Einheit / Richtung unbestätigt |
| energy_export_candidate_kwh | 1282 / 0x0502 | 1280..1283 | 0 ohne Last, Einheit / Richtung unbestätigt |

**Konkrete Gruppierung:** Ein 32-Register-FC04-Leseversuch ab 0x0000 lieferte auf beiden Slaves **NO_RESULT**; separate 16-Register-Blöcke 0..15 und 16..31 und Blöcke 48..49, 1280..1283 waren erfolgreich. Live Vorprüfung damit 8/8 Gruppentests nach Fehlversuch. Beachtet: 32-Register-Versuch ist nicht als genereller Protokollgrenzwert bewiesen.

## Firmware V0.8.0
- `src/main.cpp`: neun DAC-Felder im Cache pro Gerät, 4 gruppierte FC04-Abfragen je DAC, 150 ms Mindestabstand, 10 Sekunden Aktualisierungsintervalle. Zusammen mit zwei WS100: 4x4 = 16 Modbus-Abfragen pro kompletter 4-Geräte-Runde; vorher 12 mit nur 2 DAC-Feldern.
- Restliche Firmware einschließlich HTTP-API, USB-Konfiguration, persistenter Namen/Slave-IDs, Einmal-Freigabecode und Hintergrund-Polling blieb erhalten. Driver-Type auf `dac1100_v3_candidate` aktualisiert; gespeicherte Binärkonfiguration behält dieselbe Typsignatur `dac`.
- `GET /api/v1/measurements` hat pro DAC alle 9 neuen Felder mit `verification: "provisional"`, Status `ok/stale/unknown` und Alter. Das Status-`ok` signalisiert nur gültiges Modbus-Telegramm und frische Daten, **nicht** metrologische Verifikation der Register.
- Deutsche Oberfläche zeigt für die neuen Felder ausdrücklich `(ungeprüft)` oder `(vorläufig)`, damit unbestätigte Energiezähler nicht als abrechnungssichere kWh missverstanden werden.

## Reale Hardware-Abnahme
- Build PASS: 11.500 Bytes RAM, 88.508 Bytes Firmware-Flash; Picotool Flash-Verifikation PASS auf RP2040-UID `E462644007344333`.
- Nach Laufzeit über vier vollständige Poller-Runden: `POLL enabled=1 ok=64 failed=0`; beide DAC Slaves je 16/16 erfolgreichen FC04-Transaktionen, null Timeouts / CRC-Fehler, alle 9 DAC-Felder pro Slave im RAM `state=ok`.
- Beispiel ID3: 235,897 V, 50,000 Hz; ID4: 235,991 V, 49,951 Hz. Strom/Leistung/PF/Energie: je 0 aufgrund nicht belastetem Messkreis oder möglicher falscher Registerzuordnung.
- Natives W5500-Dashboard im Chrome auf `http://192.168.5.200/` erneut geöffnet; 4 Karten mit jeweils 9 Feldern, alle 36 Werte sichtbar, ID3/4 mit `verification=provisional` in JSON.
- **Nicht bestanden / noch erforderlich**: Vollständige metrologische Abnahme „V2 komplett korrekt“ benötigt (1) Herstellertabelle des exakten DAC1100 V2 oder eindeutig identifizierte Baugruppenversion, (2) bekannte angeschlossene Last und Abgleich zur Anzeige beider Zähler für Strom/Wirkleistung/Schein-/Blindleistung/PF, (3) kontrollierte Energiezunahme und Richtung bei Bezug/Einspeisung. Momentan keinen Netzspannungs-/Lastaufbau ohne geeignete elektrische Sicherheitsmaßnahmen.

## Betrieb
- RP2040 verbleibt nach dem Flash im automatischen MASTER-Betrieb (10s-Intervall). Keine Modbus-Schreibbefehle an Zähler ausgeführt.
