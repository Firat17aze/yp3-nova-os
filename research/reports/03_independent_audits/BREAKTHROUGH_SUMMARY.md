# BREAKTHROUGH SUMMARY

## Verdicts

| Blocker | Verdict |
|---|---|
| A-08 | **PARTIALLY_RESOLVED** — both defects fixed in prototype; bootstrap proven at instruction/ABI; full-system + installable image missing |
| C-01 | **OPEN — NEW RECOVERY EVIDENCE** — bootloader→ROM USB path found; no physical recovery; update still non-atomic |
| A-01 | **CORRECTION_VALIDATED_OFFLINE** — 6/6 gate cases; packaging/validator/boot not rebuilt |

---

## A. What did we solve technically?

1. **A08-01:** the `lvgl_busy` guard is set and then zeroed by the real
   `crt_init` memset. Independent Unicorn execution of actual bytes: busy 1 → 0.
2. **A08-02:** the real pump reads the stock `already_running`/`_lv_timer_act`
   flags and returns before LVGL; 0 calls with flags, 2 with flags clear.
3. **Bootstrap:** no timer is created from PreTask. The existing ViewTask entry
   (`0xCF8214`) and existing `lv_timer_handler` call (`0xCF8304`) are hooked;
   PreTask only writes an atomic request. The hooks execute in Unicorn and the
   lifecycle runs 24/24 on host and 24/24 as bare-metal Cortex-M4.
4. **A-01:** a 36-byte code cave validates the trailer CRC complement and entry;
   6/6 gate cases pass; FIRM length/CRC extended over the cave.
5. **C-01:** found a bootloader code path to ROM USB on FIRM failure and built a
   21/21 structural preflight. This changes the prior narrative but does not
   close C-01.

## B. What was the most important discovery?

**The ViewTask call sites already provide the bootstrap.** The previous
Single-Owner attempt was circular because it needed a timer to get a first
callback. ViewTask already has an entry and a periodic handler; patching those
two instructions is enough, with no NOVA timer and no `volatile` guard.

The second discovery is that the **stock bootloader has a code path to ROM USB
recovery** on FIRM failure, contradicting the earlier “no fallback” claim. It is
not yet a demonstrated recovery.

## C. Is there now a demonstrably viable LVGL bootstrap?

**Yes at instruction/ABI level; not yet at full-system level.** The patched
entry returns to `0xCF8218` with initialized state; the patched handler calls
the stock handler once, then the lifecycle, and returns to `0xCF8308`. The
lifecycle executes on ARM. A full RTOS run (WFI, watchdog, stock timers) was not
performed.

## D. Can `pump()` progress without violating execution safety?

**Yes in the new design:** the pump is called from ViewTask after the stock
handler returns; it does not check the stock flags. The lifecycle tests perform
10,000 pumps without starvation, and the actual preguiard pump control shows 2
LVGL/UI calls. It has **not** been run in a full LVGL/RTOS system.

## E. Which real tests were executed?

- Unicorn on **actual AG2 ELF bytes**: CRT sequence, pump starvation/control.
- Unicorn on **patched stock call sites**: entry/handler ABI and state.
- Bare-metal **Cortex-M4** lifecycle binary: 24/24.
- Host lifecycle: 24/24 + 10,000 pumps + 100 reentries.
- Mutation suite: 11/13 killed; 2 are equivalent redundant-defense mutants.
- Real gate bytes + cave: 6/6 (valid, CRC, complement, entry, magic, length).
- C-01 preflight: 21/21 structural checks.

## F. What still prevents AG3 OFFLINE_PASS?

1. No full-system RTOS/LVGL execution of the new path.
2. The prototype image is non-bootable: FIRM CRC, gate literals, trailer and
   update layout were not regenerated.
3. **Update ordering/atomicity:** the stock call sites are written before the
   hooks by the ascending updater; a power loss can leave FIRM calling erased
   code.
4. Hook code is outside FIRM authentication; must be covered.
5. ViewTask stack/watchdog margin unmeasured.
6. A-01 packaging/validator not rebuilt.
7. Physical validation absent.

## G. Is there new evidence for independent C-01 recovery?

**Yes, code-level:** `0x8204EC → 0x820448 → 0x827BDC → ROM 0x4C034` on the
FIRM-failure branch; bootloader region is never erased. Also, a host preflight
21/21. **No** physical USB 301A:2800 enumeration/write and **no** external SPI
qualification. C-01 remains open.

## H. What concrete changes should AG3 take?

- Apply `experimental_patches/A08-single-owner-source.patch` (port, linker,
  Makefile, lifecycle).
- Apply the two stock ViewTask hook words from
  `experimental_patches/A08-viewtask-hook.json` via
  `scripts/make_a08_patch.py` or an equivalent build step.
- Put hooks inside an authenticated region and solve update order.
- Regenerate FIRM CRC, gate literals, trailer and update package.
- Use the A-01 cave only after updating `mkpatch.py` and `validate_image.py`
  and recomputing FIRM CRC.
- Re-run the tests in `HANDOFF_TO_AG3.md`.

## I. Which risks remain unsolved?

- Stock-code patch/update atomicity (C-01).
- Hook authentication.
- Full RTOS/LVGL execution, stack watermark, watchdog.
- ROM USB entry/write and external SPI.
- Physical LCD/audio/BT/power.
- Gate/validator/package integration.

## J. Shortest safe path

1. **Do not install.**
2. Build a bootable AG3 prototype with hooks **inside** an authenticated
   region and a **safe write order** (hooks before stock call-site patch, or a
   fail-safe trampoline).
3. Run a full-system ViewTask loop (RTOS + stock LVGL + NOVA) and a stack
   watermark; then independent Codex review.
4. In parallel, qualify external SPI read/write on the unit, then test ROM USB
   2800 on a sacrificial unit.
5. Only after C-01 has a physical recovery path and A-08 has full-system evidence
   should a candidate be considered.

## Bottom line

The A-08 protocol dead-end is broken: there is a real ViewTask bootstrap and a
single-owner pump path with executable evidence. It is **not** a production
resolution. The update-order/authentication problem is now the main blocker to
combining A-08 with C-01.
