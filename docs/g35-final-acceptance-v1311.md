# G35 – Final acceptance baseline V1.3.11 (2026-12-08)

Baseline firmware source de72144, previous acceptance commit 2106145. Recovered stale write session without running jobs.

## Fresh checks
- Firmware unittest: 19/19; HA offline unittest: 58/58; release unittest: 12/12. Total 89/89 PASS.
- Chrome headless DOM smoke using live GET fixtures and blocked writes: requested window sizes 1440x900, 768x1024, 390x844 all PASS. This verifies interactions, not visual layout or actual mobile device rendering.
- Live gateway 192.168.5.200: EM-HA-FU-1.3.11-ota, polling true, four configured meters m1..m4, all enabled, 9/9 fields OK each. Sample maximum field ages 3051/2149/6391/4606 ms respectively. OTA signed RSA2048 mode idle.
- Configuration revision observed 27, previous checkpoint 25; cause not established. No configuration writes, OTA, deletion, or hardware changes in G35. DAC candidate fields retain their existing provisional/direction-verified classifications; transport OK does not establish metrology accuracy.

## Remaining release gates
- Human visual review on actual desktop/mobile, including clipping and localization.
- Actual save/delete acceptance on isolated test configuration with backup/restore, not production meters.
- HA installation and discovery/entity/update acceptance in actual target instance.
- Signed invalid-image and interrupted-power rollback on recovery-capable bench, not production gateway.
- Resolve DAC provisional metrology if claiming full measurement validation.

Status: regression and live read-only acceptance PASS; final unrestricted release sign-off pending. No firmware changes needed from these checks.
