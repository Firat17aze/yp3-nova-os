# Evidence levels

Every technical claim in this repository should carry one of these labels.
A claim keeps the **lowest** level its evidence supports: repeating a hypothesis
in several reports does not upgrade it.

| Label | Meaning | Typical evidence |
|---|---|---|
| `PROVEN_PHYSICAL` | Observed on the real player. | User observation of the screen/behaviour, or a read-only flash readback taken from the device. |
| `PROVEN_BINARY` | Follows directly from bytes of a firmware image, without running it. | Disassembly of the stock image, byte comparison, CRC recomputation, reproducible build hash. |
| `SUPPORTED_INFERENCE` | A reasoned conclusion consistent with binary and/or physical evidence, but not directly observed. | "ViewTask slept in `wfi`, so the watchdog fired" — consistent with the symptoms, never observed at runtime. |
| `UNVERIFIED` | A hypothesis, a guess in code, or a claim from a report that nobody re-checked. | Key labels in comments, the CPU clock, which raw code is "back". |
| `DISPROVEN` | Contradicted by later evidence. | "Page 10 is the voice recorder." |

## How to read the historical reports

The reports in [`research/reports/`](../research/reports/) were written during
development, often by different AI coding assistants working in isolated
workspaces. Many of them label conclusions `PROVEN` or say "root cause is
irrefutable" for things that were **never observed on hardware** — and several
of those confident root causes were later contradicted by the next physical
test. The curated documentation under `docs/` re-labels those claims with the
scale above. When a report and `docs/` disagree, `docs/` reflects the later,
more conservative reading; when in doubt, re-check the bytes.

## Physical tests are few

Only a handful of builds were ever installed on the device (see
[history](history/DEVELOPMENT_HISTORY.md)). Each physical observation is a
single run by one person, without a debugger, serial console or camera
recording. Treat timings ("about 5 seconds") as approximate.
