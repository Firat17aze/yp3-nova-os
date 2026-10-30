## What and why

<!-- One topic per PR. What changes, and what evidence motivates it? -->

## Evidence level

<!-- PROVEN_PHYSICAL / PROVEN_BINARY / SUPPORTED_INFERENCE / UNVERIFIED — see docs/EVIDENCE_LEVELS.md -->

## Checks

- [ ] `python tests/run_host_tests.py` passes
- [ ] `python tools/host/build_firmware.py` builds; if `nova_fw.bin` changed, I say so here
- [ ] No firmware images, dumps, packages, DBROOT files, vendor tools or personal data are included
- [ ] Docs updated (status/history/known issues) if behaviour or knowledge changed
- [ ] If this touches device behaviour, I describe how it was (or was not) tested on hardware
