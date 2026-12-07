# G30 – Native mDNS/DNS-SD-Ankündigung auf RP2040/W5500

**Datum:** 07.12.2026
**Firmware:** `EM-HA-FU-1.3.9-ota`
**Ziel:** Das Gateway veröffentlicht im bestehenden Ethernet-LAN den Home-Assistant-Zeroconf-Dienst ohne Home-Assistant-Installation auf dem Testrechner.

## Funktionsweise

mDNS verwendet UDP-Multicast an `224.0.0.251:5353` (IPv4, Link-Local). Das ist kein gewöhnlicher Subnetz-Broadcast und wird üblicherweise nicht zwischen verschiedenen VLANs geroutet. Der Dienst wird durch DNS-SD mit `_energy-meter._tcp.local.` angekündigt. Im Netzwerk werden die folgenden Antworten bereitgestellt:

- PTR `_services._dns-sd._udp.local` auf `_energy-meter._tcp.local`.
- PTR `_energy-meter._tcp.local` auf die konkrete Geräteinstanz.
- SRV der Geräteinstanz mit TCP-Port **80** und hostgebundenem Namen.
- TXT `api=1`, `path=/api/v1/info`, `mac=<Geräte-MAC>`.
- A-Record des Hostnamens auf die aktuell vom W5500 verwendete IPv4-Adresse.

Host- und Instanzname werden aus der **MAC-Adresse** gebildet, damit eine DHCP-Adressänderung oder ein Gerätetausch nicht zu einer falschen Identität führt. Beispiel für dieses Gerät: `energy-meter-024007344333.local`.

Der W5500-Responder ist in `firmware/src/mdns_advertiser.h` implementiert. Er verwendet ein begrenztes 512-Byte-UDP/DNS-Paket, antwortet nur auf relevante DNS-SD-Anfragen und sendet beim Netzwerkstart sowie regelmäßig eine passive Ankündigung. Die reguläre HTTP-/Modbus-Abfrage läuft unverändert weiter. Nach DHCP-Adressänderung wird der A-Record neu publiziert.

## Home Assistant

Die vorbereitete Integration `custom_components/energy_meter_ha_fu` erwartet laut Manifest genau `_energy-meter._tcp.local.`. Der bestehende Zeroconf-Config-Flow validiert die HTTP-Endpunkte `/api/v1/info` und `/api/v1/network`, identifiziert das Gateway über seine MAC und fordert eine ausdrückliche Bestätigung zur Aufnahme. Home Assistant wird in diesem Arbeitsschritt **nicht installiert**.

## Sicherheits- und Testgrenzen

- Das Gateway verwendet LAN-lokales mDNS, keine Cloud, kein Internet.
- IPv4-Multicast kann in managed VLANs/Routerkonfigurationen gesperrt sein. Entweder mDNS-Relay vorsehen oder manuelle IP-Einrichtung verwenden.
- Signed REST OTA ist unabhängig von mDNS. Der private Signierschlüssel bleibt nur auf dem LLO Desktop Agent.
- Ein OTA-Test beweist einen signierten Upload, die Validierung, einen Neustart und eine Versionsprüfung; automatisches Zurückrollen einer zwar signierten, aber defekten Firmware ist weiterhin nicht garantiert.
- Ein echter Home-Assistant-Live-Discovery-Test am späteren Schaltschrankstandort ist noch erforderlich.

## Live-Abnahme am 07.12.2026

- Vorher: `EM-HA-FU-1.3.8-ota`, MAC `02:40:07:34:43:33`, Konfigurationsrevision 23, signierte REST-OTA-Schnittstelle `idle`.
- Im externen Dateisystem gesichert: API-Info, Konfiguration, Netzwerk, Geräte und OTA-Status (`C:\ASH\Workspace\Runtime\EnergyMeterFlashBackup-20261207-v139-ota`). USB-C-Zugriff über **COM12** und Board-UID `E462644007344333` für eventuelle Wiederherstellung bestätigt.
- Signiertes OTA-Paket `firmware/.pio/build/ota_lab/EM-HA-FU-1.3.9-ota.ota` (191512 Bytes; SHA256 `E7E16600BB015CF34E15AA568A60598900D6FC014DDF7D9562E59DE4E0A2A22A`) lokal mit dem bestehenden privaten Schlüssel erstellt; Schlüssel bleibt außerhalb von Git.
- `firmware/tools/ota_upload.py` gegen `http://192.168.5.200` ausgeführt. REST-Upload: **HTTP 200**, `{"ok":true,"status":"staged","reboot_in_ms":3000}`; nach automatischem Neustart **`OTA_VERIFIED EM-HA-FU-1.3.9-ota`**. Dieser Weg wurde tatsächlich Ende-zu-Ende getestet.
- Echter LAN-DNS-SD-Test vom LLO Desktop Agent, Netzwerkinterface `192.168.5.27/21`, mit `firmware/tools/mdns_probe.py`: **`MDNS_DNS_SD_PASS 192.168.5.200`**. Antwort enthält PTR Browsing `_services._dns-sd._udp.local` -> `_energy-meter._tcp.local`, PTR Instanz `Energy Meter 024007344333._energy-meter._tcp.local`, SRV `energy-meter-024007344333.local:80`, TXT `api=1`, `path=/api/v1/info`, `mac=02:40:07:34:43:33` und A `192.168.5.200`. TTL 120 Sekunden.
- Nach OTA: IP `192.168.5.200` erhalten, Konfigurationsrevision 23 erhalten, Modbus-Polling **aktiv**; vier Slave-Slots `m1..m4` mit jeweils 9 Feldern `status: ok`. Git vor Test `main` sauber, Commit `c65f591` nach GitHub gepusht.
- Offline-Tests: 9/9 Firmware-Tests, 58/58 Home-Assistant-Tests, 12/12 GitHub-Release-Tests erfolgreich; PlatformIO `ota_lab` SUCCESS mit Flash-Layout-Guard PASS.

**Abgrenzung:** Keine echte Home-Assistant-Installation auf dem Test-LAN und keine automatische Home-Assistant-Gerätefreigabe. Der OTA-Positivfall ist getestet; die Recovery für absichtlich fehlerhaftes, aber gültig signiertes Image oder Stromausfall ist noch nicht validiert.