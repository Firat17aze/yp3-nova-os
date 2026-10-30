# Known issues

| # | Issue | Seen on hardware? | Notes |
|---|---|---|---|
| 1 | Interface freezes on the first frame ("Músicas") | Yes (AG7 Hotfix) | [CURRENT_STATUS.md](../CURRENT_STATUS.md) |
| 2 | Spontaneous reboot ~5 s after entering NOVA | Yes (AG7, AG7 Hotfix; ~10 s on AG4) | cause not confirmed |
| 3 | Keys produce no visible response | Yes | [keypad](../keypad/KEYPAD.md) |
| 4 | Fifth physical key not identified; no mapping validated | — | |
| 5 | Leaving NOVA (Back on Home → stock Home) never observed | — | teardown untested |
| 6 | Colour order / byte swap unknown; D1 vs D2 contradiction | Yes (probes) | [display](../display/DISPLAY_PIPELINE.md) |
| 7 | Audio playback, volume, EQ, Bluetooth, favourites never tested on device | — | host/simulator only |
| 8 | AVRCP absolute volume not wired: stock stack is AVRCP target only; the controller frames exist in `src/core/nova_avrcp.c` but no safe transmit path was found | — | |
| 9 | No brightness level control (stock exposes only on/off + timeout) | — | |
| 10 | Clock is a software counter, not persistent (no RTC found) | — | |
| 11 | Boot-time library scan of the stock firmware is unchanged | — | trigger is in the boot/mount path, before NOVA runs |
| 12 | Diagnostic ring buffer cannot be read out | — | [diagnostics](../diagnostics/DIAGNOSTICS.md) |
| 13 | CPU clock (192 MHz) for the LVGL tick is assumed | — | |
| 14 | All stock addresses tied to firmware YP3 2.0.43 | — | `verify_stock.py` |
| 15 | No proven recovery for a non-booting player | — | [recovery](../recovery/RECOVERY.md) |
