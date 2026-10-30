# Roadmap

> Development paused — community contributions welcome. Nothing here has a
> date or an owner. Start with [docs/CURRENT_STATUS.md](docs/CURRENT_STATUS.md).

Each item needs **physical evidence** to be closed unless it says otherwise.
"Done" means the result is recorded in the docs with an evidence label.

## P0 — Critical (nothing else matters until these are understood)

| Item | Done when |
|---|---|
| **Find the real cause of the reboot** | A post-reset readout of the `.noinit` ring buffer (or an equivalent on-device trace) shows what NOVA was doing in the last second before reset, and the cause is confirmed by a change that removes the reset |
| **Show that `pump` keeps running after the first frame** | A visible per-tick indicator (e.g. a counter drawn in a corner) advances on hardware |
| **Make key events reach NOVA** | Pressing each key changes something visible; raw codes logged on screen |
| **Keep stock tasks making progress** | NOVA runs ≥ 60 s with no reset while stock services (task monitor, media) keep running |
| **Stabilise the graphics loop** | Animated or changing UI elements update on hardware without stripes or tearing |
| **No memory or buffer corruption** | Stock UI works normally after leaving NOVA; DMA buffer ownership and the LVGL heap over stock draw buffers are justified or replaced |

## P1 — Functional

| Item | Done when |
|---|---|
| Menu navigation | All Home carousel entries open and close |
| Selection and confirmation | Confirm key acts on the focused item |
| Back button | Back returns one level on every screen |
| Safe exit to stock | Back on Home returns to stock Home without a reset, stock keys work afterwards |
| Repeatable entry | Enter/exit NOVA 10 times in a row without a reset |
| Lifecycle validation | Entry, teardown and re-entry paths each observed with the ring buffer |
| Identify the fifth key | Physical key ↔ raw code table recorded for all five keys |
| Settle colour order | One probe that draws known RGB565 values, photographed |

## P2 — Features (already written, never run on hardware)

| Item | Notes |
|---|---|
| Music playback through stock MediaTask | play by index, pause/resume, seek, next/previous, auto-advance |
| Library browsing | tracks, artists, albums from the stock `DBROOT` |
| Settings | theme, shuffle, repeat, volume, EQ |
| Interface and themes | three themes; check legibility on the real panel |
| Favourites | stock LIKE database |
| Bluetooth screen | power, scan, connect, forget |
| AVRCP absolute volume | needs a safe transmit path; stock stack is target-only |

## P3 — Developer experience

| Item | Done when |
|---|---|
| Better build scripts | single command for payload + optional local package, cross-platform; done for the payload (`tools/host/build_firmware.py`) |
| Automated tests | host tests in CI (done); add tests for `port.c` logic with mocked stock symbols |
| Diagnostics | a way to read the ring buffer without writing flash |
| Emulation harness | run `nova_entry`/`pump` against an emulated stock image (an ARM emulator lab existed during development but depended on private images) |
| Documentation | keep `docs/` in sync with every physical test |
| CI | payload build reproducibility check, link check |

Matching GitHub issues carry the labels `bug`, `hardware`, `firmware`,
`reverse-engineering`, `lvgl`, `documentation`, `help wanted`, and
`good first issue` only for tasks that need no device or deep firmware
experience.
