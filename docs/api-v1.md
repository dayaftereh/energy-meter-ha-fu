# Energy Meter HA-FU — Local REST API

Firmware: `EM-HA-FU-1.1.0` · API version: **1** · Default endpoint: `http://192.168.5.200` (DHCP address, may change).

This document is served **by the RP2040 itself** at `GET /api/v1/docs.md`. The dashboard uses the same REST endpoints. No WebSocket, MQTT, Home Assistant discovery, TLS, or account-based authentication is currently implemented.

## HTTP endpoints

| Method | Path | Purpose |
| --- | --- | --- |
| GET | `/` or `/index.html` | Responsive HTML dashboard |
| GET | `/api/v1/info` | Firmware, uptime, polling, IP |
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

**GET /api/v1/config** returns `schema_version:2`, `revision`, `read_only:false`, `requires_usb_unlock:false`, `max_devices:32`, `active_count` and the same active `devices` array.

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

## Operation and limitations

Modbus RTU: 9600 baud, 8N1; read-only field polling by the RP2040, nominal cadence ~10 seconds. With 32 active meters, actual refresh can exceed 10 seconds. Offline devices are backed off. Cached readings are served over HTTP. Network IP is obtained through DHCP. Configuration persists in two alternating CRC32-validated 4-KiB flash banks; a simulated interrupted write recovered correctly, but real power removal during write remains untested.

This document describes the deployed functionality as of firmware 1.1.0. Keep client integrations tolerant of unknown extra fields and non-finite/invalid data represented by null.
