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
