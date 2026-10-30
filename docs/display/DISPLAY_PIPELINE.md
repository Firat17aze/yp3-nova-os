# Display pipeline (LVGL → LCD)

```mermaid
flowchart LR
    UI["NOVA screens"] --> LV["LVGL 8.0.2 render<br/>128×20 px buffer b1 (.bss)"]
    LV --> FCB["flush_cb (port.c)"]
    FCB -->|"req{cmd=4, x, y, w, h, flag=1}"| LW["stock lcd_write 0x00D637AA<br/>dev = *0x0081D3B4 (/dev/lcd)"]
    LW --> DMA["SPI + DMA → panel"]
    DMA -->|"ISR clears 0x0081D46A"| FCB
    FCB -->|"busy == 0"| RDY["lv_disp_flush_ready()"]
    FCB -->|"still busy after timeout"| LOG["diag event 0x3E,<br/>buffer NOT released"]
```

| Item | Value | Level |
|---|---|---|
| Resolution | 128×160, portrait | `PROVEN_BINARY` (stock driver registration), `PROVEN_PHYSICAL` (fills the panel) |
| Controller | GC9106-class (`gc9106_lcd_init` `0x00D6481C`: `FE`, `EF`, MADCTL `0xD0`, COLMOD `0x05`) | `PROVEN_BINARY` (init sequence); part number on the glass not checked |
| Pixel format | RGB565 over SPI | `PROVEN_BINARY` (COLMOD 5) |
| Write path | `lcd_write(dev, pixels, 0, &req)` with `cmd = 4` | `PROVEN_BINARY` (stock `flush_cb` at `0x00811674` does the same); `PROVEN_PHYSICAL` (D1, AG7) |
| Busy flag | byte `0x0081D46A`, cleared by the DMA completion ISR | `SUPPORTED_INFERENCE` |
| `req.flag` (offset 17) | `1` = driver skips its own 16-bit byte reversal | `SUPPORTED_INFERENCE` |
| Colour order on glass | unknown | `UNVERIFIED` |

## History of display problems

| Build | Symptom | Explanation on record |
|---|---|---|
| D1 | Solid colour (blue for `0xF800`) | `PROVEN_PHYSICAL` that writes reach the panel |
| D2 | Solid red for the same `0xF800` | unexplained |
| AG7 | Black horizontal stripes over the UI | `flush_ready` called immediately, buffer overwritten during DMA (`SUPPORTED_INFERENCE`) |
| AG7 Hotfix | Stripes gone, frame static | consistent with waiting on the busy flag; static frame is a separate problem |

## Not to be confused with

The **bootloader** contains a generic Sitronix ST7789S 240×320 init and a
240×320 clear. That is SDK code used during SD update screens; it does not
describe the panel the application uses.
