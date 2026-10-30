# NOVA OS ↔ SL6801 — integration (EXPERIMENTAL, nothing flashed)

All addresses below were proven from `evidence/flash_dump/flash_run1.bin` (disassembly cited).

## Resolved blockers
| Blocker | Result | Evidence |
|---|---|---|
| Physical display | **128×160**, GC9106 panel (132×162 controller), RGB565 | stock `lv_disp_drv_register` wrapper 0xD626C4 stores hor/ver from literal `0x00A00080` @0xCF8368; draw bufs 0x81E87A/0x82107A are 128×40×2 apart; main firmware LCD init `gc9106_lcd_init` @0xD6481C (`FE`,`EF`, MADCTL 0xD0, COLMOD 0x05). The 240×320 ST7789S clear is the bootloader's generic SDK code, not the app panel. |
| LCD routines | high level `lcd_write(dev, pixels, 0, &req{cmd=4,x,y,w,h,flag@17=1})` @0xD637AA, dev handle `*0x81D3B4` ("/dev/lcd"); low level cmd 0x8152CC / data 0x8152D8 `void(uint8)` | stock `flush_cb` 0x811674 (RAM overlay) |
| Buttons | keypad indev, stock `read_cb` 0xD21110 → LVGL keys. raw 0x22 UP, 0x20 DOWN, 0x42 LEFT, 0x43 RIGHT, 0x21 ENTER, 0x45→0x81, 0x34→0x92, 0x25→0xA0; action 0x30 press / 0x10 release / 0x40-0x60 long (0x82..0xA3) | 0xD21110..0xD21312, registration 0xD21338 |
| RAM | stock init registers `{0x870000, 0x6000}` (0xD66504 call @0x805250) — the old 0x86B000+84 KB window collided. Free: **0x86B000–0x870000 (20 KB)**. NOVA `.data/.bss` = 13 KB there; NOVA LVGL heap (20 472 B) reuses the stock draw buffers 0x81E880–0x823878, valid because the stock refresh/indev timers are paused first (`lv_timer_t.paused` @+20, proven in stock `lv_timer_create` 0xD59020). Big buffers (64 KB indexes, 13 KB queue) come from the ROM heap (`alloc` 0x9D50, `free` 0x9E3C, `free_size` 0x9E88; stock wrapper 0xCF780C) with a free-size check and an empty-library fallback. | |
| DBROOT streaming | `nova_lib_build_stream` + 8-record cache over FatFs: `f_open` 0xD777CC, `f_lseek` 0xD76C0A (FSIZE_t 64-bit), `f_read` 0xD76854, `f_close` 0xD77C9C | stock db_audio.db reader 0xD6F138; `tests/test_stream.c` (3 293 checks, 0 fail): 1 631 artists / 2 138 albums (accent-folded), no hash collision, search 3 283 reads |
| update.up | file = 0x100 header (`CONFIG`, size@6=0x100, len@0x10, crc16@0x14, `SL6801`@0x16, 0x55AA@0xFE) + flash image from byte 0; bootloader writes 0xD000..EOF, skips if FIRM timestamp (0xE004) unchanged, verifies with its own CRC vs flash read-back (`crc cmp`), never rewrites 0x0..0xD000 | `sd_update` 0x827850..0x827B98 |

## Hook
`bl page10_process` stub @**0xD0F0E6** (dispatcher 0xD0ED0C, jump table 0xD0EF64) → `bl nova_page_process`.
Page 10 is the recorder (`page10 record/path malloc fail`), reached only from the menu: boot and the
main menu (page 1) stay stock, so a NOVA fault cannot block the path to the stock SD-update menu.

## Candidate (build/fw)
```
mingw32-make -C fw && arm-none-eabi-objcopy -O binary build/fw/nova_fw.elf build/fw/nova_fw.bin
arm-none-eabi-nm build/fw/nova_fw.elf > build/fw/nova_fw.nm
py -I tools/mkpatch.py  evidence/flash_dump/flash_run1.bin build/fw/nova_fw.bin 00da4000 0xd0f0e6 build/fw/flash_nova_candidate.bin
py -I tools/mkupdate.py evidence/flash_dump/flash_run1.bin build/fw/flash_nova_candidate.bin build/fw/update.up
py -I tools/mkupdate.py build/fw/flash_nova_candidate.bin evidence/flash_dump/flash_run1.bin build/fw/update_restore_stock.up
py -I tools/validate_image.py evidence/flash_dump/flash_run1.bin build/fw/flash_nova_candidate.bin build/fw/nova_fw.bin build/fw/nova_fw.nm build/fw/update.up
```
`validate_image.py`: 25/25 PASS — only NOVA area + stub + FIRM timestamp + FIRM CRC differ; bootloader
and PSMP untouched; FIRM/TONE CRC16 and FIRM loadCrc (0x68E1) valid; hook resolves; every stock call
target starts with a push; `.bss` 0x86B078–0x86E350; no newlib heap; update.up header/payload consistent.
NOVA UI verified in the simulator with the device heap size (20 KB): peak 15.4 KB.

## Viability
Feasible as an experiment: every interface NOVA needs is proven and statically checked. Remaining risks,
in order, all only observable on hardware:
1. **Dispatch cadence** — `nova_page_process` runs only when the stock dispatcher calls page 10; if that
   happens only on events, NOVA redraws only on key presses (UI usable, animations/progress stall).
2. **Stack** — NOVA renders on the stock GUI task stack (size unknown); LVGL needs ~1–2 KB.
3. **Colour byte order** — stock LVGL's `LV_COLOR_16_SWAP` is not proven; wrong order = swapped colours, not a crash.
4. **ROM heap size** — if < ~90 KB free, NOVA starts with an empty library (logged via ROM printf).
5. **Leaving NOVA** — no return to the stock UI yet (stock timers stay paused): power-cycle to exit.
6. Key labels of raw 0x45/0x34/0x25 (mapped to back / play / home) are guesses.
7. CPU clock for the tick (192 MHz) is a hypothesis: wrong value = wrong animation speed only.
8. Audio: no stock player hookup yet; Now Playing runs on the simulated clock.

## Recovery
- update.up never touches 0x0..0xD000 (bootloader) or PSMP.
- `update_restore_stock.up` reinstalls the stock FIRM (its timestamp differs from the candidate's, so
  the bootloader accepts it) through the same stock SD-update menu, which stays reachable because the
  hook is off the boot path.
- If FIRM fails to load (CRC/load error) the bootloader enters PC/USB update mode (boot decision, FIRMWARE_MAP).
- Not yet proven: a write path over USB. `tools/sl_flash_read.py` only reads; the full 2 MiB backup
  `evidence/flash_dump/flash_run1.bin` exists, but restoring it without the SD-update menu needs a
  flash-write tool that has not been built or tested.

## Final phase (2026-10-22)
- Continuous refresh: stock `lv_timer_create` 0xD59020 (cb, period, user_data) registers `pump` (20 ms) on the stock GUI loop.
- Safe exit: ESC on NOVA home → free ROM-heap blocks, `f_close`, mark stock screen fully dirty (`lv_disp_t` inv_areas@48, inv_p@336; layout proven by stock bg_opa@41/bg_color@42 writes), resume stock timers; messages then go to the original `page10_process` 0xD01728 until the dispatcher page id (0x81CDEA) leaves 10, which re-arms NOVA. Re-entry re-runs crt init (fresh LVGL). Session state in `.noinit`, validated against the stock timer's cb.
- Audio: NOT integrated. Proven: decoder formats mp3/wav/aac/m4a/wma/flac/ape/ogg (`crab` command 0xD3DF34); GUI→app bus `msg(page, type, param, event)` 0xD23510; stock Music Play forwards keys as `msg(4, 5, key, evt)` (key 0=prev, 1=play/pause, 2=next; evt 4=click, 5/6=long start/end, 8=repeat/seek). Missing: the consumer semantics for "play track N/path", volume and progress read-back. Without them NOVA's queue cannot drive the stock player, so audio stays on the simulated clock.
- Recovery reality: SD restore needs a booting firmware (the update flag is set from the stock menu). Bootloader "update from pc" mode (0x820448) is entered when FIRM fails to load or the PMU flag is set; its USB protocol, boot key and write path are unverified (DUMP_METHOD_EVALUATION §4). External SPI programming of the Puya 2 MiB NOR is the only last resort and was not checked physically.

## Audio trace (in progress, nothing implemented yet)
- `music_cmd` 0xD23510 posts to the GUI task itself (hdr 0x06060B03, type 6) → dispatcher → `page4_process` 0xD08A90 (Music Play). kind 5 = button: short-click handlers labelled by printf: pre / play / next / speed / repeat / loop.
- Stock player state struct **0x81BC84**: +0 list mode (0..5, setter 0xCFF260 resets index on change), +32 current index (get 0xCFF0FC / set 0xCFF23C), +36 count (0xCFF19C), +22 repeat-ish byte.
- **Mode 0 index = db_audio.db record number** (= NOVA track id): path resolver 0xCFEE60(mode, idx, buf, len) → mode 0 → 0xD6D1F8 → db_audio record reader 0xD6F1AC.
- Player command: 0xCFEC60(cmd) builds {mode, index, +4} → **0xCFEBC8(req, cmd)** posts type-7 msg to task 8 (msg: cmd@8, mode@9, args@13..). Observed cmds: play button 0/2/3 chosen from state 0xD44CB8() flags (0x10001→0, 0x40004→3, 0x20002→2), shuffle prev 4, shuffle next 5, speed 7 (0xCFEC90).
- Non-shuffle next/prev: set index via 0xCFF23C then UI helpers 0xD08448/0xD083C4/0xD08668 (page-4 UI, do not call from NOVA). The call that actually starts playback at the new index is NOT yet identified.
- NEXT STEP: find task 8's consumer of type-7 messages (MgrTask 0xD400B8 / manager_Q 0xD3FF8C; DbsTask 0xD3FCE4 is the DB service) and map cmd values → start-at-index, volume, seek, position/duration getters. Only then implement `nova_audio_t` on device.

## Checkpoint — native audio (2026-10-22)
Implemented (fw/port.c `stock_audio`, linked symbols in fw/nova_fw.ld):
- MediaTask = task 8 (created 0xD40354, id byte +84 = 8); queue handler 0xD40308; type 7 → 0xD43E40, which dispatches on state `*0x81CF4C`: 0 IDLE 0xD4131C, 1 0xD42D94, 2 SPKPLAY 0xD419E0, 16 BTREADY 0xD42110, 17 BTPLAY 0xD436B4, 18 0xD42684.
- Command payload (relative to msg+8): +0 cmd, +1 mode, +5 index, +9 arg1, +13 arg2 (built by 0xCFEBC8(req{mode,index,arg1,arg2}, cmd)).
- SPKPLAY commands (labels from the stock printf): 0 play (uses index), 1 stop, 2 pause, 3 resume, 4 previous, 5 next, 6 time query, 7 speed (arg2), 8 eqmode (arg2), 9 seekab, 10 forward = seek to arg1 seconds (arg2 != 1; `ioctl(handle, 0x103, s*1000)`), 11 volume (arg2 → ioctl 0x109), 18 bt open, 19 bt close.
- NOVA play(track) = set mode 0 (0xCFF260), set index (0xCFF23C), cmd 0 — exactly what the stock page does. Pause/resume = cmd 2/3, seek = cmd 10. Duration = info(0xD40B58)+12 (s). Position = `*0x81CF4C+24` (paired with the duration in the stock time reply; unit inferred, ms accepted defensively). End of track: the stock service auto-advances; NOVA detects the stock index change and plays its own next (queue/shuffle/repeat stay NOVA's).
Still simulated / not wired: volume (stock path is key events to tasks 8/11 with an unproven level range), speed/EQ (arg ranges unproven).

## Bluetooth findings (not implemented)
- Stack: A2DP source + `spark_bt_avrcp_tg` (AVRCP **Target only**: GetCapabilities 0x10, GetPlayStatus, RegisterNotification 0x31; unknown PDUs → "avrcp rcv pid err"). No AVRCP Controller and no SetAbsoluteVolume (0x50): unified remote volume would need a new AVRCP CT on the AV/C channel — real blocker.
- Pairing manager 0xCF89C4 (pairing/paired/unpaired, paired-list max), inquiry/unpair shell commands (table @0xCFA120), stock paired-list page 35. MediaTask cmds 18/19 route audio to/from BT (BTREADY/BTPLAY states).
- NEXT: map the pairing manager's message API (callers of 0xCF89C4) before any BT UI.

## Library scan (not implemented)
- Per-database dirty flags dumped by 0xD3EDFC ("audio/video/.../all dirty"); DB service DbsTask 0xD3FCE4, opcode handler 0xD3F948 (build/delete/enter dir/build fpl); `watch_music_db_is_dirty` 0xCFA4AA.
- NEXT: find the writers of the dirty flags (the db functions around 0xD6CFF0–0xD6E3D8) and the boot/USB-unplug path that requests a rebuild, before changing anything.

## Not started
Brightness, date/time, EQ UI, favorites (stock `like` db exists: "like build result"/"like dirty").

## Checkpoint — volume + BT/scan evidence (2026-10-22b)
Legend: [IMPL] in code & builds · [STATIC] address/arg proven from dump, not coded · [PHYS] needs device.

### Volume — [IMPL], correctness [PHYS]
- fw/port.c `volume_get/volume_set/volume_flush`. Reuses the stock mechanism exactly:
  - per-output level store 0x81BC30: +44 wired, +48 BT(A2DP), +52 ?, +56 phone (0..100; stock clamps 0/60/100).
  - type selector 0xCFC5C4 (2=BT,3=phone,else wired); level getter 0xCFC5A8; packed value = type<<16 | level (same as stock callback 0xCFE944).
  - NOVA sets the level word and sends MediaTask cmd 11 (volume) via sl_media_cmd; MediaTask applies it through the registered volume cb (0xCFE944) → ioctl 0x109 on the audio handle (0xD3E2FC), the same path the stock Vol+/Vol- keys use.
  - Debounced NV persistence: sl_vol_nv_save 0xCFE79C (NV record 26) 2 s after the last change and on exit.
- Linked symbols added to fw/nova_fw.ld. Packages regenerated; validate_image 29/29 PASS; regression all pass.
- BT output volume: the same store has a dedicated +48 BT level and the volume cb runs in BTPLAY state, so NOVA's scale attenuates the A2DP **source stream** to the earbuds (real effect). It does NOT set the earbud's own absolute volume — see AVRCP below.

### Bluetooth API — [STATIC] (addresses proven, not yet coded; no UI built)
- Control (shell table 0xCFA120): bt_open 0xD923BC(mode), bt_close 0xD923E4, destroy 0xD92404, inquiry_start 0xD92408, inquiry_stop 0xD92428, unpair(dev) 0xD92448, a2dp_connect(dev) 0xD9247C, a2dp_disconnect 0xD924B0. All post an 8-byte msg via 0xD921E0; args r0=4, with a device-entry pointer for pair/connect/unpair.
- Device lists at 0x81BC0C: inquiry list and paired list, each entry 80 B — +0 sta, +4..+9 bdaddr (6), +12 cod, +16 name. Dump helper 0xCF87D4. Pairing manager/event handler 0xCF89C4 (pairing/paired/unpaired, paired max). Stock paired-list UI = page 35.
- Reconnection: stock reconnects known devices on bt_open; MediaTask cmds 18/19 route audio to/from BT (states BTREADY 16 / BTPLAY 17). NEXT: build a NOVA BT screen calling the above + read the two lists for display.

### AVRCP / absolute volume — [STATIC] finding
- Firmware implements AVRCP **Target only** (`spark_bt_avrcp_tg_entry` 0xD8CA38): it parses incoming AV/C (GetCapabilities/GetPlayStatus/RegisterNotification), responds, and unknown PDUs → "avrcp rcv pid err". There is **no AVRCP Controller and no SetAbsoluteVolume (0x50) sender**.
- Consequence: NOVA cannot set the earbud's internal absolute volume with the stock stack. This is a firmware-capability gap, not a hardware limit — the L2CAP/AVCTP/SDP layers and an AV/C channel exist (shell: l2cap 0xD8A1A8, sdp 0xD91070, avrcp 0xD8D68C), so an AVRCP CT could be added, but that is new protocol code and untestable here. Fallback (relative vol commands) also needs a CT. Logged as a real blocker.
- Practical mitigation already in place: NOVA's unified scale controls the A2DP source stream level (+48), which does change loudness at the earbud; it just can't move the earbud's own volume setting.

### Library scan — [STATIC]
- Blocking scan uses UI strings at 0xC52xxx ("Do not remove the card or power off while file scanning."). Trigger is the boot/mount path when a DBROOT index marks itself dirty. Per-db dirty flags dumped by 0xD3EDFC; dirty state is stored inside each DBROOT db file (FatFs FIL fields +0x5C/+0x60), get/set around 0xD6CFF0–0xD6E394 (setter chain 0xD6DD8C). `watch_music_db_is_dirty` 0xCFA4AA compares.
- NOT changed (DBROOT integrity): need to identify the exact mount-time comparison (FAT change detection) before suppressing. NEXT: trace the caller that shows the 0xC52xxx scanning string and what it checks before calling the DbsTask build opcode (0xD3F948).

### Not started — [none]
Brightness, date/time, EQ, favorites (stock `like` db). No proven call addresses gathered yet.

## Checkpoint — Bluetooth screen (2026-10-22c)
Legend: [IMPL] code & builds · [STATIC] proven address/layout, runtime unverified · [PHYS] needs device.

### Bluetooth screen — [IMPL], device behaviour [PHYS]
- New files: src/ui/nova_bt.h (nova_bt_t interface), src/ui/scr_bt.c (screen). Entry point: Settings → "Bluetooth" row. Integrated into the 3 themes and physical-button nav via nova_vlist. Sim stub in sim/main.c (fake fictional) verified visually in Aurora.
- Screen: power toggle; paired list (name + bdaddr tail, "Conectado" marker); "Buscar" (inquiry start/stop) + found list. ENTER = toggle / connect / disconnect / scan; RIGHT on a paired device = forget. Lists re-polled every 500 ms.
- Device backend (fw/port.c `stock_bt`, symbols in fw/nova_fw.ld, all proven from the shell BT table 0xCFA120 / dump 0xCF87D4):
  - sl_bt_open 0xD923BC(2), sl_bt_close 0xD923E4, inquiry start/stop 0xD92408/0xD92428, a2dp connect(&entry) 0xD9247C, disconnect 0xD924B0, unpair(&entry) 0xD92448.
  - Manager 0x81BC0C: +2 inq count, +3 paired count, +8 inq list ptr, +12 paired list ptr. Entry 80 B: +0 state, +4..9 bdaddr, +12 cod, +16 name. Empty slot = bdaddr all-zero. Reads are defensive (clamp 30 slots, 12 shown, NUL-bounded name copy).
  - enabled() = local flag OR MediaTask state BTREADY/BTPLAY; routing() = MediaTask BTPLAY/BTREADY. These two heuristics are [STATIC]-unverified (no proven stock "bt on" flag); connect-marker uses entry state>=4 [STATIC].
- Packages regenerated; validate_image 33/33 PASS; regression all pass. Previous image preserved (git-free; prior sha in earlier checkpoints).

### Needs physical validation [PHYS]
- That sl_bt_open(2) powers BT and auto-reconnects known devices; that connect/disconnect/unpair act on the right entry; that the manager offsets/counts are read correctly at runtime; that "enabled"/"connected" heuristics match reality; inquiry populates the found list.

### AVRCP absolute volume — unchanged [STATIC blocker]
Still TG-only; no CT/SetAbsoluteVolume. NOVA's scale attenuates the A2DP source stream (real) but cannot set the earbud's internal volume. Goal preserved; needs a new AVRCP Controller (evidence insufficient to implement safely).

### Not started this session
Brightness, date/time, EQ, favorites (no proven call addresses gathered). Scanning/dirty: deferred per instruction until the mount-time trigger is proven.

## Checkpoint — full pass (2026-10-23)
IMPL this pass: audio progress/duration fixed to real seconds (no fictional time on device); BT connected-state uses real value 3 (0xCF9176) not a heuristic; favorites (heart on Now Playing, LV_KEY_HOME toggle, stock LIKE 0xCFF0A8/0xCFF354 by path, flag player+20); equalizer selector in Settings (7 presets, MediaTask cmd 8). New symbols in nova_fw.ld. RAM .bss 0x86B078–0x86E858 (ok). validate_image 35/35; host regression all pass; stability churn clean.
BLOCKED confirmed: AVRCP absolute volume (TG-only), RTC/clock (none), brightness level (none), favorites list (db_like enumeration unproven), boot scanning (boot-path trigger, no safe patch proven).
NEXT (physical): prove an independent recovery path before any write; then bench-test via the Recorder-page hook. See docs/NOVA_FINAL_STATUS.md.

## Checkpoint — features pass (2026-10-23b)
IMPL: Favorites (heart + Favorites screen + Home item; db_like.db = 542-B DBROOT records, resolved by path; stock LIKE 0xCFF354/0xCFF0A8); EQ selector (7 presets, MediaTask cmd 8); software clock + adjuster (no RTC, not persisted); AVRCP Controller frame module src/core/nova_avrcp.c (SetAbsoluteVolume 0x50 + VOLUME_CHANGED 0x0D, PID 0x110E, vendor 0x001958) host-tested 31 checks.
AVRCP transmit BLOCKED: send callback is AVRCP ctx[16] (ctx from 0xD8CAC0) but takes a stock message-object (181-B alloc 0xD911F0) of unproven format; not wired (unsafe/untestable). A2DP attenuation kept.
BLOCKED: brightness level (no HW API), RTC persistence (no RTC), boot scanning (boot-path patch unproven), USB/SPI recovery (write unproven).
Build: validate_image 35/35; host regression 90786 checks 0 fail; RAM .bss 0x86B078-0x86EA30. Packages regenerated; prev preserved (*.prev.*).
NEXT (physical): prove recovery first; then reverse the AVRCP message-object to wire absolute volume; bench-test via Recorder-page hook.

## Checkpoint — recovery prep (2026-10-23c)
Recovery investigation (no device writes): bootloader 0x0-0xD000 + mask ROM never rewritten by update.up → survive any flash corruption. Boot decision 0x8204EC: FIRM load failure routes to "update from pc" USB mode (0x820448→0x827BDC, ROM handlers 0x4C034/0x58xx in mask ROM = not in SPI dump, SmartLink proprietary protocol). Vendor CDB 0xC0+cmd: READID0x00/READ0x07/CRC0x82 proven read-only; WRITE0x02/ERASE0x03-06 documented (ilyakurdyukov) UNTESTED here.
New tools (non-destructive): tools/sl_recovery_diag.py (read-only health + region/full compare), tools/sl_recovery_plan.py (offline erase+write+CRC plan → build/fw/recovery_plan_stock.txt). No writer tool built by design.
mkupdate.py gained --cover: update_restore_stock.up regenerated → byte-perfect rollback (restored==stock, 0 diffs; bootloader+PSMP intact; NOVA region erased to 0xFF). validate_image 35/35.
External SPI: Puya ID 85 14 (P25Q16 class, 2 MiB SOIC-8). VOLTAGE 3.3V-vs-1.8V must be confirmed from chip marking before clipping; CH341A 5V risk flagged; flashrom backup-verify-write-verify.
Bench procedure + pass/fail/abort in docs/NOVA_RECOVERY.md. VERDICT unchanged: BLOCKED for install until a proven write path (USB or SPI) exists — write never tested on this unit.
