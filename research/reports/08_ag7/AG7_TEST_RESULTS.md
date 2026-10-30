# AG7 Verification & Test Results (Hotfix Final v2)
**YP3 NOVA OS AG7 — Complete Test Suite & Validation Records**

---

## 1. Static & Build Verification Summary

| Verification Target | Specification | Result | Status |
|---|---|---|---|
| **C Toolchain** | ARM GNU Toolchain 14.2.Rel1 | 149/149 compilation units | **PASS** |
| **Linker Alignment** | `ENTRY(nova_entry)` @ `0x00DA4000` | Address: `0x00DA4000`, Thumb: `0x00DA4001` | **PASS** |
| **RAM Section Isolation** | Window `0x0086B000..0x00870000` | `.data` (116 B) + `.bss` (15,420 B) + `.noinit` (272 B) | **PASS** |
| **Stock Stack Safety** | Stack top `0x0086AE98` | Offset margin: >350 bytes from RAM origin | **PASS** |
| **Gate Assembled Prefix** | 112 bytes machine code match | Byte-for-byte identical to hardware reference | **PASS** |
| **Gate Fallback Address** | `page24_init \| 1` | Verified `0x00D04325` | **PASS** |
| **Gate Success Address** | `nova_entry \| 1` | Verified `0x00DA4001` | **PASS** |
| **Trailer Verification** | Trailer at payload end == Gate literals | `len=250276`, `crc_word=0x93D96C26` | **PASS** |
| **Old Trailer Address Check** | `0x1E0DF4` (VA `0x00DE0DF4`) | Matches `nova_fw.bin` code; zero truncation/overlap | **PASS** |
| **Package Header** | 256 bytes, `CONFIG`...`SL6801`...`0x55AA` | Header valid, payload range `0..0x1E2000` | **PASS** |
| **LCD DMA Sync** | Polling `0x0081D46A` before `flush_ready` | Timeout returns without releasing buffer on busy | **PASS** |
| **Keypad Dispatcher** | PreTask handshake via `0x00D0ED0C` | `sl_page_state[0x68]=0x5A` set legitimately | **PASS** |
| **Watchdog Feeding** | Legitimate feed via ViewTask `0x00CF82A4` | `0x0081D124 |= 0xFF` removed; natural loop restored | **PASS** |

---

## 2. Dynamic Keypad Navigation Test Suite (`test_keypad_nav.c`)

The test suite exercises the exact hardware keypad translation state machine against all 9 NOVA OS screens and all 4 physical keys:
- GPIO `0x42` (Left)
- GPIO `0x43` (Right)
- ADC `0x25` (Center / Action)
- GPIO `0x45` (Back / Power)

### Execution Output:
```
ok   test_translation_table
ok   test_end_to_end_navigation
137 checks, 0 failures
```

### Coverage Breakdown:
1. **Translation Table (24 checks)**:
   - Short clicks, long-press starts, repeat ticks, and releases across all raw hardware codes (`0x42`, `0x43`, `0x25`, `0x45`, `0x21`, `0x34`, `0x22`, `0x20`).
2. **Watch Key Work Filter (12 checks)**:
   - Verifies power keys (`0x37`, `0x47`) and keylock (`0x38`) are filtered and never corrupt the UI queue.
   - Verifies long-press Back (`0x45` @ action `0x40`/`0x50`/`0x60`) is caught by stock power manager.
3. **End-to-End Screen Navigation (101 checks)**:
   - **Home Screen**: Left/Right circular carousel traversal. Action button enters selected app.
   - **Tracks Screen**: Virtual list scrolling, fast-scroll page jumps via hold Left/Right.
   - **Now Playing Screen**: Play/Pause toggle, volume adjustments (+/-5% per hold tick), Options/Seek mode toggle via hold Action (`0x25`), track seek (+/-10s), shuffle toggle, repeat cycle.
   - **Favorites Screen**: Item selection and playback launch.
   - **Search Screen**: Virtual keyboard navigation and text entry.
   - **Settings Screen**: Submenu navigation (Bluetooth, Equalizer, Clock, Theme).
   - **Clock Screen**: Hour/minute selection and +/- adjustments via Left/Right and hold.
   - **Bluetooth Screen**: Scan start/stop, device list selection, connect/disconnect/unpair.
   - **Stack Navigation & Back Button**: Pressing Back (`0x45`) traverses up the hierarchy: `Submenu -> Main Menu -> Home -> Exit`.

---

## 3. Disassembly Audit of Hook & Entry Point

```arm
00d0dd34:  f092 f41c   bl  0x00da0570   <-- Patched BL to Gate (Offset +0x92838)
00d0dd38:  e751        b.n 0x00d0dbde  <-- Return address preserved in LR
```

Inside Gate (`0x00DA0570`):
```arm
00da0570:  0fb4        push {r0-r3}
00da0572:  1c48        ldr  r0, [pc, #112]  @ 0x41564F4E ('NOVA')
00da0574:  1c49        ldr  r1, [pc, #112]  @ 0x00DA4000 (Base)
...
00da05cc:  0fbc        pop  {r0-r3}
00da05ce:  6047        bx   ip              @ On success: 0x00DA4001; On fallback: 0x00D04325
```
Both paths pop `{r0-r3}`, restoring registers cleanly. Zero stack leakage. Zero registers clobbered.
