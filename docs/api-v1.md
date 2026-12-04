# Energy Meter HA-FU — Local REST API

Firmware: `EM-HA-FU-1.2.3` · API version: **1** · Default endpoint: `http://192.168.5.200` (DHCP address, may change).

This document is served **by the RP2040 itself** at `GET /api/v1/docs.md`. The dashboard uses the same REST endpoints. No WebSocket, MQTT, Home Assistant discovery, TLS, or account-based authentication is currently implemented.

## HTTP endpoints

| Method | Path | Purpose |
| --- | --- | --- |
| GET | `/` or `/index.html` | Responsive HTML dashboard |
| GET | `/api/v1/info` | Firmware, uptime, polling, IP |
| GET | /api/v1/network | Network mode, MAC, IP, mask, gateway, DNS and LED status |
| POST | /api/v1/network | Set DHCP or static IPv4 from the local LAN |
| GET | `/api/v1/devices` | Active devices, stable slot, model, slave ID |
| GET | `/api/v1/measurements` | Current RAM-cached readings and freshness |
| GET | `/api/v1/config` | Current editable configuration and revision |
| POST | `/api/v1/config` | Add, update or delete a meter |
| GET | `/api/v1/docs.md` | This machine-readable Markdown documentation |

All GET responses except this Markdown page are JSON (`application/json; charset=utf-8`). Refreshing the measurements API does **not** initiate extra Modbus transactions.

## Example read-only requests

```bash
curl http://192.168.5.200/api/v1/info
curl http://192.168.5.200/api/v1/devices
curl http://192.168.5.200/api/v1/measurements
curl http://192.168.5.200/api/v1/config
curl -o energy-meter-api.md http://192.168.5.200/api/v1/docs.md
```

**GET /api/v1/info** JSON keys: `api_version` (integer), `firmware` (string), `uptime_ms` (integer), `polling` (boolean), `ip` (string).

**GET /api/v1/devices** returns `{"api_version":1,"devices":[...]}`. Each active device has `device_id` (stable slot-derived ID such as `m3`), `slot` (integer 1–32), `slave_id` (integer 1–247), `name` (UTF-8 string), `driver_type` (`ws100_1943` or `dac1100_v2_candidate`), `enabled` (boolean). Empty slots are omitted.

**GET /api/v1/measurements** returns `api_version`, `uptime_ms`, `polling`, and `devices`. Each device contains `device_id`, `slave_id` and a `fields` object. Individual field readings include `value` (number or null), `status` (`ok`, `stale`, `unknown`) and `age_ms` (integer or null); DAC1100 V2 entries also include `verification:"provisional"`. Do not interpret stale or unknown as zero.

**GET /api/v1/config** returns `schema_version:3`, `revision`, `read_only:false`, `requires_usb_unlock:false`, `max_devices:32`, `active_count` and the same active `devices` array.

## Modifying configuration (trusted LAN only)

`POST /api/v1/config` accepts a UTF-8 `text/plain` body, with **newline-separated fields**. Set `X-Local-Config: 1`. Browsers must use the same origin; the device rejects mismatched `Origin` if supplied. No login or USB PIN is required. **This is not authentication**: other clients on the trusted LAN can write. Do not expose port 80 to the Internet.

Add new device in first free slot:
```
add
17
dac
Workshop Meter
```

Update existing slot 3:
```
update
3
17
dac
Workshop Meter
```

Delete slot 3:
```
delete
3
```

Send as plain text with explicit newline characters:
```bash
curl -X POST http://192.168.5.200/api/v1/config \
  -H 'Content-Type: text/plain; charset=UTF-8' \
  -H 'X-Local-Config: 1' \
  --data-binary $'add\n17\ndac\nWorkshop Meter'
```

For success, the device replies `{"ok":true,"revision":17}` (revision varies). Invalid operations return HTTP 403 with `{"ok":false,"error":"..."}`. Possible errors include `duplicate`, `slot`, `slave`, `name`, `type`, `full`, `not_found`, `flash`, and `request_rejected`. There is currently no transactional batch endpoint or optimistic-concurrency header.

Rules: slave ID must be unique and 1–247; name must be 1–39 UTF-8 bytes and pass validation; driver type must be `ws` or `dac`; the hardware meter's own Modbus address is **not modified** by this API. Up to 32 slots can be configured. A device with no response remains configurable but shows unavailable readings.

## Measurement field keys

WS100-1943: `voltage_v`, `current_a`, `active_power_w`, `apparent_power_va`, `reactive_power_var`, `frequency_hz`, `power_factor`, `energy_import_kwh`, `energy_export_kwh`.

DAC1100 V2 (candidate mapping): `voltage_candidate_v`, `current_candidate_a`, `active_power_candidate_w`, `reactive_power_candidate_var`, `apparent_power_candidate_va`, `power_factor_candidate`, `frequency_candidate_hz`, `energy_import_candidate_kwh`, `energy_export_candidate_kwh`.

DAC power/energy registers and energy direction are **not yet calibrated against a known load**. Treat these values as provisional, not billing-grade.

## Network settings and error LED

GET /api/v1/network returns mode (dhcp or static), mac (immutable RP2040-derived address), ip, mask, gateway, dns, link, connected, dhcp_ok, config_revision and led_mode.

POST /api/v1/network uses a text/plain body and the header X-Local-Config: 1. No login is implemented, so this is for a trusted local LAN only.

DHCP payload:
- dhcp

Static IPv4 payload is five newline-separated lines: static, IPv4 address, subnet mask, gateway and DNS address. Example:
1. static
2. 192.168.5.201
3. 255.255.248.0
4. 192.168.2.1
5. 192.168.2.1

The five lines above must be sent without numbered prefixes. IPv4 octets, contiguous mask, subnet membership and network/broadcast address are checked. IP conflicts are NOT detected; reserve the chosen address on the LAN. The device saves network settings in dual-bank flash and applies them two seconds after the HTTP reply. Open the new device URL after changing its IP address.

Emergency recovery through USB: the serial command net dhcp reset saves DHCP and restores network access. No unlock code.

Active-low ERROR LED D26/GP19 signals healthy with one brief 100ms pulse every three seconds, network warnings with two pulses, recent Modbus errors with three pulses and no Modbus readings for 60 seconds with a rapid flash. Diagnostic status: LED_MODE in the USB status output and led_mode in the network API.

## Operation and limitations

Modbus RTU: 9600 baud, 8N1; read-only field polling by the RP2040, nominal cadence ~10 seconds. With 32 active meters, actual refresh can exceed 10 seconds. Offline devices are backed off. Cached readings are served over HTTP. Network IP is obtained through DHCP. Configuration persists in two alternating CRC32-validated 4-KiB flash banks; a simulated interrupted write recovered correctly, but real power removal during write remains untested.

This document describes the deployed functionality as of firmware 1.2.3. Keep client integrations tolerant of unknown extra fields and non-finite/invalid data represented by null.


## Signed firmware OTA (EXPERIMENTAL - v1.3.0-ota laboratory)

OTA is included only in the special platformio_ota_lab.ini build. The published v1.2.3 release has no OTA endpoint. The OTA build must first be flashed over physical USB while recovery is accessible.

- GET /api/v1/ota: JSON status containing ota_supported, signature scheme, state, accepted/rejected counters and maximum binary size.
- POST /api/v1/ota: raw application/octet-stream body containing a binary firmware image followed immediately by its 256-byte RSA-2048/SHA-256 PKCS#1 v1.5 signature. No multipart or chunked transfer. Required header: X-OTA-Board: energy-meter-ha-fu/rp2040-w5500. Binary size from 16 KiB through 1,966,080 B; signature adds 256 B. The signature is verified using the public key embedded in firmware; private key is never part of firmware or Git.
- A rejected or incomplete upload does not issue the OTA bootloader command. The device returns HTTP 400. A valid upload returns a JSON result with ok=true, status=staged and reboot_in_ms=3000. The device reboots after the response. A status check after reconnect verifies the new firmware version.
- Build machine signing: powershell -File tools/ota_sign.ps1 -Binary .pio/build/ota_lab/firmware.bin -Output .pio/build/ota_lab/firmware.ota.
- Home Assistant or upload computer: python tools/ota_upload.py --url http://DEVICE-IP firmware.ota. HA needs only the already-signed OTA artifact, not the private signing key.
- HTTP on trusted LAN; RSA signing prevents firmware tampering but does not stop replay/downgrade to older signed images or denial of service from LAN devices. Use network isolation and an authenticated HTTPS reverse proxy for unattended deployment.
- The Arduino-Pico OTA bootloader can recover from certain interrupted copy operations but does NOT guarantee automatic recovery if a correctly signed yet malfunctioning firmware fails to initialize Ethernet. USB rescue remains necessary until bad-app recovery and power-cut tests pass.

