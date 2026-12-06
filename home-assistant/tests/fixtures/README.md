# API-v1 Test-Fixtures

These eight JSON examples were generated from **read-only, live responses** of an Energy Meter RP2040/W5500 device running firmware EM-HA-FU-1.3.4-ota. They preserve the real field names, nesting, supported profiles, status flags and API types, but **do not contain real device identity, internal IP, network configuration, device labels, meter readings, cumulative energy or uptime**.

Captured endpoint / fixture pairs:

- `GET /api/v1/info` → `info.json`
- `GET /api/v1/devices` → `devices.json`
- `GET /api/v1/config` → `config.json`
- `GET /api/v1/measurements` → `measurements.json`
- `GET /api/v1/ota` → `ota.json`
- **Synthetic failure fixtures** built from the live response structure: `measurements_stale.json`, `config_empty.json`, `measurements_empty.json`.

`measurement_schema.json` in the parent directory maps all 18 reported WS100-1943 and provisional DAC1100-V2 fields to correct HA units, device classes and state classes. The test contract is checked using:

```powershell
python -m unittest discover -s home-assistant/tests -p "test_*.py" -v
```

The optional capture tool is `../build_api_fixtures.py`:

```powershell
python home-assistant/tests/build_api_fixtures.py --capture --url http://DEVICE-IP
```

It **overwrites the eight fixtures** and is deliberately opt-in. The capture is GET-only; it does not modify configuration, stage firmware, restart HA or flash a board. It expects two WS100 and two DAC1100 test devices. Do not use a production meter with unknown software or private configuration without reviewing the capture tool.

## Contract boundaries

- `GET /api/v1/measurements` returns the **RAM cache**; polling via HTTP does not trigger a new Modbus transaction.
- `fields[field].status` may be `ok`, `stale`, `unknown`; absent/invalid readings must be represented as unavailable, **not zero**.
- `fields[field].age_ms` can be a nonnegative integer or null.
- `verification: "provisional"` on DAC candidate fields means energy and direction are **not hardware-verified**.
- `device_id` currently derives from the slot (`m1`, `m2`, ...). `slot` is an integer 1–32, Modbus `slave_id` is 1–247, device `driver_type` is either `ws100_1943` or `dac1100_v2_candidate`.
- `schema_version:3` / `max_devices:32` are the current configuration contract; `revision` changes after configuration updates.
- `GET /api/v1/ota` proves that signed RSA2048/SHA256 staging is supported, **not** that unattended recovery from a valid but broken firmware is proven.

## Error behaviors for the next task

HTTP connection timeout, invalid JSON, unexpected API version, missing fields, unknown driver, temporarily missing device and device-restart races are client-level fault conditions and must be tested by **mocking the HTTP client** in roadmap task 3. They are intentionally not represented as fabricated firmware response objects. Current task 1 tests perform static structural and semantic validation.

No live Home Assistant integration is installed by these fixtures.
