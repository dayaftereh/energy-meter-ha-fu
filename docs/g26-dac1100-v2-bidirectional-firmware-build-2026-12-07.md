# G26 – DAC1100 V2: Bidirektionale Richtungspruefung und neuer Firmware-Build

**Datum:** 07.12.2026
**Geraet:** Energy Meter HA-FU RP2040/W5500, Modbus DAC1100 V2, Slave 3 und Slave 4.

## Beobachtete Live-Messungen (GET /api/v1/measurements)

| Messwert | DAC-4 Bezug (16:30 MEZ) | DAC-3 Einspeisung (16:46 MEZ) |
|---|---:|---:|
| Strom `current_candidate_a` | +0,105 bis +0,106 A | **+0,132 bis +0,133 A** |
| Wirkleistung `active_power_candidate_w` | +8,535 bis +8,646 W | **-9,491 bis -9,614 W** |
| Leistungsfaktor | +0,403 bis +0,411 | -0,329 bis -0,332 |
| Energiebezug `energy_import_candidate_kwh` | 0,001 kWh (vorher 0,000) | 0,000 kWh |
| Energieeinspeisung `energy_export_candidate_kwh` | 0,000 kWh | **0,001 kWh (vorher 0,000)** |

Bei beiden DAC-3-Abfragen (15:46:00 und 15:46:11 UTC) waren die Werte `status: ok`. DAC-3 stand bei der vorigen Beobachtung um 15:30:40 UTC noch bei 0,000 kWh Einspeisung. DAC-4 wurde zuvor in positiver Bezugsrichtung beobachtet und dokumentiert: [G25](g25-dac1100-v2-positive-import-live-validation-2026-12-07.md).

## Was als nachgewiesen gilt

**PASS (Richtungs-Funktionspruefung):**

- Positiver Bezug -> DAC-4 positive Wirkleistung und steigender Bezugsenergie-Zaehler.
- Negative Einspeisung -> DAC-3 negative Wirkleistung und steigender Einspeiseenergie-Zaehler.
- Keine automatische Neuberechnung oder Vertauschung der zwei kumulativen kWh-Zaehlwerke aus momentaner Wirkleistung.

**Nicht nachgewiesen (bleibt vorlaeufig):**

- **Vorzeichen des DAC-Stroms:** Auch bei negativer Wirkleistung wird ein positiver Stromwert (+0,132 A) gemeldet. Dieser Strom ist als Betrag zu behandeln und gerade **nicht als signierter Strom bestaetigt**.
- Die korrekte absolute Kalibrierung, Blind- und Scheinleistung, Frequenz und Langzeit-/Resetverhalten sind nicht mit einem unabhaengigen Referenzzaehler nachgewiesen.
- Das Home-Assistant-Energiedashboard bleibt fuer diese DAC-Kandidaten vorerst gesperrt; bisherige stabil verwendete JSON-Feldnamen mit `candidate` bleiben aus Kompatibilitaetsgruenden bestehen.

## Firmware-Build

- Neue Quellversion: `EM-HA-FU-1.3.5-ota`.
- API v1 behält die bestehenden DAC-Feldnamen und Registeradressen bei.
- Einzelne nachgewiesene Werte tragen neu `verification: "direction_verified"`: `active_power_candidate_w`, `energy_import_candidate_kwh`, `energy_export_candidate_kwh`.
- Die anderen DAC-Felder bleiben `verification: "provisional"`, besonders `current_candidate_a` mit ungeprueftem Stromvorzeichen.
- Die Weboberflaeche ersetzt die pauschale Warnung "Ungeprüft" durch den differenzierten Hinweis **"Richtung geprüft; übrige Werte vorläufig"**.
- Die Build-Konfiguration fuer das vorhandene OTA-Laborimage bleibt `firmware/platformio_ota_lab.ini` mit Flash-Sektor-Schutz; es wird kein Flashlayout oder Schema von Config-Banken geaendert.
- Ausgabe (nur auf LLO Desktop Agent): `firmware/.pio/build/ota_lab/firmware.bin` und `firmware/.pio/build/ota_lab/firmware.uf2`.
- Der Build erstellt **kein freigegebenes signiertes GitHub-OTA-Release**. Ein Flash/OTA ist nicht durch diesen Entwicklungsauftrag ausgefuehrt.
- Build-Ergebnis: **PlatformIO ota_lab SUCCESS**, Flash-Layout-Guard **PASS**, 181504 Byte BIN und 363008 Byte UF2. Bin-SHA256: `20474DECF1A8CA1EBBC0E78C17D3C9AE5C65B6F6951515968CCF02E6F9BE7CBD`. UF2-SHA256: `24796FB907B1FBB390B0E55E1C2DD9BE7C51B772FB4E32095A1BBD0D77880776`.
- Regressionstests: 5 Firmware-Pruefungen, 58 Home-Assistant-Tests, 12 GitHub-Release-Tests erfolgreich.

**Freigabe:** Richtung funktional nachgewiesen; keine metrologische Vollzulassung. Vor dem produktiven Einsatz und vor Home-Assistant-Aktivierung der DAC-Energiestatistik weitere Validierungen erforderlich.

Die Messdaten stehen maschinenlesbar in [firmware/validation/dac1100-v2-direction-validation.json](../firmware/validation/dac1100-v2-direction-validation.json).
