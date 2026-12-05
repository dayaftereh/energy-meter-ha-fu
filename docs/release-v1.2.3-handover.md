**Hinweis zum Monorepo-Umzug am 2026-12-05:** Firmware-Quellen und PlatformIO-Dateien liegen ab jetzt unter firmware/. Dieser fruehere Releasebericht dokumentiert den historischen Zustand. Siehe [G11](g11-monorepo-consolidation.md) fuer aktuelle Befehle und Pfade.

# Energy Meter HA-FU – V1.2.3 Release & Handover

**Prepared:** 2026-12-04  
**Source repository on LLO Desktop Agent:** `C:\ASH\Workspace\Projects\energy-meter-ha-fu`  
**Hardware snapshot:** `hardware/kicad/`, sourced from `energie-meter-rp2040` RC0.6.58  
**Firmware target:** RP2040 UID `E462644007344333` + W5500 + Modbus RTU/RS485 (9600 8N1).

## Acceptance boundary

Release V1.2.3 intentionally supports only two physical meter drivers: **B+G E-Tech WS100-1943** and **DAC1100 V2**. A third model requires a new dedicated driver and tests; no generic register editor. Supports up to **32** active configuration slots, with **any unique IDs 1–247**; gaps such as 1, 7, 23 and 100 are allowed.

Firmware includes adaptive ~10-second field refresh and offline backoff, native HTTP measurements and editing, DE/EN HMI, API Markdown rendered and served directly, DHCP/static network management, dual-sector CRC/commit-marker config persistence and GP19 active-low status LED. Readable information and local configuration over HTTP is **trusted-LAN only** (no TLS, no login). No Home Assistant integration is included in V1.

## Evidence at handover

- Most recent observed release image: `EM-HA-FU-1.2.3` on hardware, W5500 link up, DHCP `192.168.5.200`, MAC `02:40:07:34:43:33`; current IP may change with DHCP.
- Both A/B config banks validated after reboots; config schema3, revision 23 with 4 slots: WS100 at IDs 1, 2; DAC V2 at IDs 3, 4.
- User physically attached small PSU to **WS100 Slave 1**; live API captured 237.94 V, 0.111 A, **9 W active**, 26 VA apparent, PF0.34 and 50 Hz; see [first live load checkpoint](g8-first-live-load-and-release-checkpoint.md).
- Browser configuration add/delete of a temporary Slave 17 had previously passed, restored 4 meters.
- Ethernet static ↔ DHCP transitions saved in flash, reboot restored DHCP.
- One boot sequence previously produced transient Modbus timeouts, later recovered to >48 normal successful reads; boot failure cause still open. One DHCP lease attempt sometimes fails but auto-retry exists.

## Known release limitations

- DAC1100 V2 power/energy candidate register interpretation and sign/negative direction have **not** been verified under defined load.
- WS100 reverse-flow sign and separate import/export energy not yet fully verified.
- Refresh of all 32 meters within ten seconds is **not guaranteed** at 9600 baud.
- Long-term soak, actual power loss while writing flash, hardware optical LED pattern timing, and boot-time RTU/DHCP edge cases remain open. No claim of billing-grade measurement accuracy.
- Home Assistant (including discovery/WebSocket/MQTT) **not installed or integrated**. Bring gateway to target network, then connect it as a REST client; use read-only `GET /api/v1/measurements` and docs `GET /api/v1/docs.md`. This does not require firmware changes.
- No network-accessible factory reset bypass; safe emergency USB console command `net dhcp reset`. A web button would not help if the IP itself is unreachable.

## Release packaging and deployment

The repo now includes current firmware, standalone HTML source in `web/index.html`, REST Markdown source `docs/api-v1.md`, KiCad source and RC0.6.58 manufacturing archives. Build with the configured PlatformIO environment, which runs `tools/check_flash_layout.py` to prevent overwriting config sectors. To update embedded assets, run `python tools/embed_web.py` and `python tools/embed_docs.py` before building.

The external Git remote must be configured before a push. Create **private** repository, e.g. `automation-gmbh/energy-meter-ha-fu`, set `origin` and push `main` plus release tag. If the repository is not provisioned, the local commit and tag are still valid, but **do not claim a GitHub push**.

## Optional home deployment process

1. Disconnect and transport hardware safely; connect Ethernet and power at final location.
2. Discover DHCP lease by MAC or USB status; access `http://<gateway-ip>/` only from a trusted LAN.
3. Review configured Slaves and network; avoid externally reachable HTTP configuration.
4. Configure Home Assistant to poll cached JSON from `/api/v1/measurements`, with unavailable/stale semantics respected; consult `/api/v1/docs.md`.
5. Do not infer export signs or DAC energy registers until separately verified.
