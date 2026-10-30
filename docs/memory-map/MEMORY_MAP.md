# Memory map

## Address space (`PROVEN_BINARY` unless marked)

| Range | Content |
|---|---|
| `0x00000000`–`0x0005C000` | Boot ROM (mask ROM; never dumped). ROM API used by NOVA: `printf` `0x2B0`, `malloc` `0x9D50`, `free` `0x9E3C`, free-size `0x9E88` |
| `0x00804800`–`0x00805800` | `FIRM` RAM block: vector table + reset code (copied from flash `0xE030`) |
| `0x0080C000`–`0x0081AACC` | RAM code/data overlay copied from flash (`SUPPORTED_INFERENCE`, strong) |
| `0x0081AACC`–`0x0086AE98` | Stock `.bss` (zeroed at reset); stock stack top `0x0086AE98` |
| `0x0081E87A` / `0x0082107A` | Stock LVGL draw buffers, 128×40×2 B each |
| `0x0081FBC0`– | Bootloader load address (only during boot/update) |
| **`0x0086B000`–`0x00870000`** | **Free window used by NOVA** for `.data`, `.bss`, `.noinit` (20 KiB) |
| `0x00870000`–`0x00876000` | Registered by stock init as a reserved region (`{0x870000, 0x6000}`) — an early NOVA layout collided with it |
| `0x00C00000`–`0x00E00000` | Flash XIP window |
| `0x00DA0570` | Gate |
| `0x00DA4000`– | NOVA payload (`.text`, `.rodata`, `.data` load image) |
| `0xE0001000` / `0xE0001004` | DWT control / cycle counter |

## NOVA RAM use (AG7 Final v2 link, `PROVEN_BINARY` from the map file)

| Section | Size |
|---|---|
| `.data` | 116 B |
| `.bss` | 15,420 B |
| `.noinit` | 272 B (`st` + diagnostic ring buffer) |
| LVGL heap | 20,472 B at `0x0081E880` (stock draw buffers) — not in NOVA's window |
| Library indexes, queue | ROM heap, sized from the track count, checked against free space |

## Stock variables NOVA reads or writes

| Address | Meaning | Access | Level |
|---|---|---|---|
| `0x0081BC0C` | Bluetooth manager (lists at +8 / +12, 80-byte entries) | read | `PROVEN_BINARY` |
| `0x0081BC30` | Settings/state block: +2 keylock, +44/+48/+56 volume levels | read/write | `PROVEN_BINARY` (offsets); byte 0 meaning contested |
| `0x0081BC6C` | ViewTask work flag (bit 0) | **write** (`\|= 1`) | `PROVEN_BINARY` (read by ViewTask loop) |
| `0x0081BC84` | Stock music player state (+0 mode, +20 like flag, +32 index) | read | `PROVEN_BINARY` |
| `0x0081CDF8` | Stock keypad indev driver | read | `PROVEN_BINARY` |
| `0x0081CF4C` | MediaTask state | read | `PROVEN_BINARY` |
| `0x0081D120` / `0x0081D124` | Task monitor registration / alive bits | (hotfix wrote `0x0081D124`; Final v2 does not) | `PROVEN_BINARY` |
| `0x0081D198` | Stock `lv_disp_t*` (refresh timer at +4, invalidation fields at +48/+304/+336) | write (pause, invalidate) | `PROVEN_BINARY` |
| `0x0081D3B4` | `/dev/lcd` handle | read | `PROVEN_BINARY` |
| `0x0081D46A` | LCD DMA busy | read | `SUPPORTED_INFERENCE` |
| `0x00823D05` | Page state block (+10, +11, +0x68) | read | `PROVEN_BINARY` |
| `0x00823D7A`–`7C` | Key mailbox: raw, action, pending | read/clear | `PROVEN_BINARY` |

All of these are specific to firmware **YP3 2.0.43**.
