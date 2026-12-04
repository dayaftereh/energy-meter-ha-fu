# G3 Ethernet-Wiederinbetriebnahme und native Chrome-QA – 2026-12-04

## Hintergrund
Der Nutzer hat Netzwerkkabel und Netzwerkdose getauscht. Vorher wechselte der W5500-Link zwischen UP/DOWN und es gab keine DHCP-Lease. Nach Wechsel wurde das aktualisierte Board erneut auf dem LLO Desktop Agent live geprüft.

## Netzwerk
- Ziel-RP2040 UID `E462644007344333`, laufende Firmware V0.6.4 initial.
- PHY `0xBF`: 100 Mbit/s Full Duplex; 24/24 serielle Live-Statussamples `LINK=UP` und `DHCP=PASS`.
- **DHCP-IP `192.168.5.200`, Maske `255.255.248.0`**. Nach Neustart/Flash V0.6.5 erneut DHCP PASS (ein Versuch), 100M full link.
- Die Messung belegt Verbesserung nach dem Kabel-/Dosentausch; sie beweist nicht alleine, welches Bauteil defekt war.
- USB `diag` V0.6.4 vor Flash ID1 136, ID2 136, ID3/4 68 erfolgreiche FC03/FC04 Reads, null Timeouts/CRC/Exceptions; V0.6.5 nach Flash ID1 9, ID2 8, ID3/4 4 Reads, null Fehler. Board wurde im MASTER mit weiterlaufendem 10-s-Polling belassen.

## Native HTTP-Problem entdeckt und repariert
- Chrome Agent-Session `br-af0516c3e47bd19d`, direkte URL `http://192.168.5.200/`.
- V0.6.4: Alle vier GET APIs lieferten HTTP 200 und gueltige JSON-Daten; der HTML-Body wurde aber exakt bei 2048 Bytes abgeschnitten (W5500 TX-Socket-Buffer). Dadurch fehlte das abschliessende JavaScript, Dashboard zeigte nur 'Lade Messwerte ...'.
- Fix V0.6.5 in `src/main.cpp`: HTML wird mit expliziter `Content-Length` ueber 512-Byte-Bloecke geschrieben; nach jedem Block `EthernetClient.flush()` und vor `stop()` noch einmal Flush. Die Gesamtseite hat 2618 Bytes.
- Build mit PlatformIO PASS, Firmware V0.6.5 ueber UID identifiziert, Flash per Picotool geladen und verifiziert PASS. Keine Veraenderung der Zaehlereinstellungen.
- Browser nach Flash: HTTP GET '/' liefert `Content-Length: 2618`, vollstaendiges `</html>`, Skript mit `setInterval(tick,10000)`, Dashboard rendert vier Meter und Konfigurations-Tabelle mit vier Eintraegen. 
- Native GET `/api/v1/info`, `/api/v1/devices`, `/api/v1/measurements`, `/api/v1/config`: **alle HTTP 200, gueltiges JSON**. `info.ip=192.168.5.200`, vier Device-Objekte, `config.revision=3`. Dashboard direkt im agent-managed Chrome erreichbar.
- Natives HTTP bleibt absichtlich nur lesend; keine authentisierten Konfigurationsaenderungen ueber LAN. DAC1100 Registerwerte provisorische Kandidaten; WebSocket/HomeAssistant/Core1/A-B Speicher noch offen.

## Ergebnis
G3 Ethernet-Link/DHCP und nativer HTTP-Read-only-Grundtest nach Wechsel **bestanden**. Noch erforderlich: laengerer LAN-/HTTP-Dauerbetrieb, Netzwerkunterbruch-/Reconnect-Test, Security, Home Assistant und erweiterte Konfiguration. Board bleibt live mit periodischem Modbus-Polling.

## Chrome
Direkt im LLO Desktop Agent geoeffnet: `http://192.168.5.200/`. Der alte USB-Preview-Service wurde vor der Live-Netzwerkdiagnose gestoppt; Browser testet inzwischen ausschliesslich das native Board.
