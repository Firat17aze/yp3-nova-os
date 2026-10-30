# Inventory of the original workspaces

The project lived in ~28 separate local workspaces (one per attempt, audit or
assistant), about 60 GB in total, most of it duplicated toolchains, LVGL
copies, Ghidra, backups of the music card and flash images. This table
records what each held and what came into this repository. Workspace names are
kept because the reports refer to them.

| Workspace | Content | Brought into the repository |
|---|---|---|
| `YP3-NOVA` | Baseline: first reverse engineering, docs, simulator, tests, analysis tools, dumps, card backup, Ghidra | Tools → `tools/`; docs → `research/reports/01_baseline_rev_eng/`. Dumps, backups, Ghidra: excluded |
| `YP3-NOVA-KEYPAD` | Keypad layer, preserved earlier versions, patches | Keypad report → `research/reports/02_*`; code superseded by AG7 |
| `YP3-NOVA-ANTIGRAVITY` | First "fix" pass by another assistant | Superseded (source differs from AG7 in 3 files only) |
| `YP3-NOVA-AG2-INTEGRATED` | Integration of 17 audit findings | Selected reports → `02_ag2_integration/` |
| `YP3-NOVA-CODEX-REGRESSION` | Independent audit of AG2 | Audit report |
| `YP3-NOVA-SECURITY-A08`, `-C01`, `-MEMORY`, `YP3-NOVA-POWER-LIFECYCLE`, `YP3-NOVA-DATA-INTEGRITY` | Thematic audits (concurrency, recovery, memory, power, storage) | Final verdicts and key matrices → `03_independent_audits/` |
| `YP3-NOVA-DEEPSEEK-BREAKTHROUGH`, `-DEEPSEEK-UX` | A-08 research, UX review, simulator screenshots of the private library | Summary + navigation map; screenshots excluded |
| `YP3-NOVA-GPT-EXECUTION-ORACLE` | Formal model / mutation testing of the A-08 design | Not included (depends on private images; superseded design) |
| `YP3-NOVA-OPENCODE-ARM-LAB`, `-PERF`, `-QA`, `-SIM`, `-STRESS` | Emulator lab, benchmarks, preflight checker, Windows demo simulator, fuzzing | Simulator (`sim/`) and fictional demo data generator; the rest not included |
| `YP3-NOVA-SWARM` | Multi-agent orchestration experiment | Not included (process tooling, not firmware knowledge) |
| `YP3-NOVA-AG3-INTEGRATED` | AG3 build and checkpoints | Executive report |
| `YP3-NOVA-CLAUDE-FINAL-BARRIER` | AG3 rebuild/fix, install record, vendor flashloader analysis, A-08/A-01/C-01 reports | Reports → `04_ag3_install/`. Vendor tool, `smartlink_flash` copy, dumps excluded |
| `YP3-NOVA-RECOVERY`, `-CLAUDE-RECOVERY-V2` | Recovery planning (V2 empty) | Reports → `04_ag3_install/` |
| `YP3-NOVA-AG4-DIAGNOSTIC` | AG4 analysis, OpenPod comparison, `update.up` format | Reports → `05_ag4/` |
| `YP3-NOVA-AG5-FIX`, `YP3-NOVA-HARDWARE-DIAGNOSTIC` | AG5 build, readbacks after AG5/AG6 | Reports → `06_ag5/`; readbacks excluded |
| `YP3-NOVA-AG6-FIX` | AG6 build, D1 and D2 probes | Probe sources → `experiments/`, AG6 patcher → `experiments/ag6_page24_init_hook/`, reports → `07_ag6_d1_d2/` |
| `YP3-NOVA-AG7-INTEGRATED` | AG7 Final v2 sources, scripts, tests, candidate | **Reference source** → `src/`, `tests/`, `tools/host/mkpatch_ag7.py`; hotfix scripts → `experiments/`; reports → `08_ag7/`; candidate images excluded |
| `YP3-NOVA-HANDOFF` | Review bundle (zip) of selected code/docs | Not needed (subset of the above) |

## Source comparison

A hash comparison of the 38–39 C/H files across the source-bearing
workspaces showed AG7 is a superset: compared with the simulator workspace,
AG7 changes `lv_conf.h` (colour swap), `scr_clock.c`, `scr_home.c`,
`scr_search.c`, `scr_settings.c`, and carries its own `src/fw/port.c` (the
device port, rewritten at every attempt; older versions are in each
workspace's `fw/` folder and described in the history).
No file present in an earlier workspace was missing from AG7. The AG7 sources
were therefore taken as the reference, and they rebuild the AG7 artifacts
bit-for-bit.
