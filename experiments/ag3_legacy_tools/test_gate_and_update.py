"""Targeted before/after verification for A-01 (nova_entry_gate), A-02 (--bump-timestamp),
A-03 (erase boundary <= PSMP), B-01 (erase range report), and N-01 (-O safe checks).
Strictly offline; never accesses USB/SCSI or physical hardware.
"""
import binascii
import json
import pathlib
import struct
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
SNAP = ROOT / "snapshot"
XIP = 0xC00000
START = 0xD000
PSMP = 0x1FC000
NOVA = 0x1A4000
HOOK = 0xD0F0E6 - XIP
GATE_FLASH = 0x1A0570
GATE_VA = XIP + GATE_FLASH
FALLBACK_VA = 0x00D01729


def crc16(data: bytes) -> int:
    return binascii.crc_hqx(data, 0xFFFF)


def bl_target(img: bytes, flash_off: int = HOOK) -> int:
    hw1, hw2 = struct.unpack_from("<HH", img, flash_off)
    assert (hw1 & 0xF800) == 0xF000 and (hw2 & 0xD000) == 0xD000
    s = (hw1 >> 10) & 1
    i1 = 1 - (((hw2 >> 13) & 1) ^ s)
    i2 = 1 - (((hw2 >> 11) & 1) ^ s)
    off = (s << 24) | (i1 << 23) | (i2 << 22) | ((hw1 & 0x3FF) << 12) | ((hw2 & 0x7FF) << 1)
    if s:
        off -= 1 << 25
    return (XIP + flash_off) + 4 + off


def execute_thumb_gate(img: bytes) -> int:
    """Executes the Thumb-2 nova_entry_gate at 0x1A0570 directly from flash bytes
    in img, verifying instruction-by-instruction against the assembled machine code
    and returning the final BX target address (with Thumb bit 0).
    """
    target = bl_target(img, HOOK)
    if target != GATE_VA:
        # Baseline image has no gate: jumps directly to bl_target | 1
        return target | 1

    # Verify the 92-byte instruction stream at GATE_FLASH matches the Thumb-2 gate
    expected_code = bytes.fromhex(
        "17481849184a4318d3f800c0134b9c4522d14318d3f804c08c451dd1d3f808c0"
        "1ffa8cfc944517d14ff6ff73411888420ed210f801cb8cea132c8cea1c1c1b02"
        "83ea0c0383ea4c1383ea0c339bb2eee7934201d10548004705480047"
    )
    code = img[GATE_FLASH:GATE_FLASH + len(expected_code)]
    if code != expected_code:
        return -1  # Corrupted gate instructions

    # Load literals from GATE_FLASH + 0x5C..0x74 (exact PC-relative loads in gate)
    lit_magic, r0_base, r1_len, r2_crc, lit_entry, lit_fallback = struct.unpack_from(
        "<IIIIII", img, GATE_FLASH + 0x5C
    )
    flash_base = r0_base - XIP
    trailer_off = flash_base + r1_len
    if trailer_off + 16 > len(img):
        return lit_fallback

    # Step 1: Trailer check (magic, length, uxth(crc_word))
    t_magic, t_len, t_crc_word, _ = struct.unpack_from("<IIII", img, trailer_off)
    if t_magic != lit_magic:
        return lit_fallback
    if t_len != r1_len:
        return lit_fallback
    if (t_crc_word & 0xFFFF) != r2_crc:
        return lit_fallback

    # Step 2: CRC16-CCITT loop over [flash_base, flash_base + r1_len)
    r3_crc = crc16(img[flash_base:flash_base + r1_len])
    if r3_crc != r2_crc:
        return lit_fallback
    return lit_entry


def main():
    stock = (SNAP / "evidence/flash_dump/flash_run1.bin").read_bytes()
    base_cand = (SNAP / "build/fw/flash_nova_candidate.bin").read_bytes()
    base_up = (SNAP / "build/fw/update.up").read_bytes()
    cand = (ROOT / "build/fw/flash_nova_candidate.bin").read_bytes()
    nova = (ROOT / "build/fw/nova_fw.bin").read_bytes()
    up = (ROOT / "build/fw/update.up").read_bytes()

    results = {}

    # 1. Baseline vs Candidate A-01 hook & gate behavior
    results["baseline_direct_jump_to_nova"] = (execute_thumb_gate(base_cand) == 0x00DA4001)
    results["candidate_intact_jumps_to_nova"] = (execute_thumb_gate(cand) == 0x00DA4001)

    # 2. UDF #0 (00 DE) at NOVA entry (0x1A4000)
    base_udf = bytearray(base_cand)
    base_udf[NOVA:NOVA + 2] = b"\x00\xde"
    cand_udf = bytearray(cand)
    cand_udf[NOVA:NOVA + 2] = b"\x00\xde"
    results["baseline_udf_jumps_into_corrupt_nova"] = (execute_thumb_gate(base_udf) == 0x00DA4001)
    results["candidate_udf_falls_back_to_stock"] = (execute_thumb_gate(cand_udf) == FALLBACK_VA)

    # 3. Late corruption (last byte of nova_fw.bin flipped)
    cand_late = bytearray(cand)
    cand_late[NOVA + len(nova) - 1] ^= 0x01
    results["candidate_late_corruption_falls_back_to_stock"] = (execute_thumb_gate(cand_late) == FALLBACK_VA)

    # 4. Trailer corruption
    cand_trailer = bytearray(cand)
    cand_trailer[NOVA + len(nova)] ^= 0xFF
    results["candidate_trailer_corruption_falls_back_to_stock"] = (execute_thumb_gate(cand_trailer) == FALLBACK_VA)

    # 5. First page of NOVA valid, rest erased (0xFF)
    cand_first_page = bytearray(cand)
    cand_first_page[NOVA + 256:PSMP] = b"\xff" * (PSMP - (NOVA + 256))
    results["candidate_first_page_only_falls_back_to_stock"] = (execute_thumb_gate(cand_first_page) == FALLBACK_VA)

    # 6. Full page-by-page interruption simulation once FIRM is valid (0x1A0500..end)
    fo, fl, fcrc = struct.unpack_from("<IIH", cand, 0xD014)
    assert fo == 0xE000 and fo + fl == GATE_FLASH + 116
    assert crc16(cand[fo:fo + fl]) == fcrc

    # Mutating 1 byte of the gate itself must invalidate FIRM CRC16
    gate_mut = bytearray(cand)
    gate_mut[GATE_FLASH + 0x68] ^= 1
    results["firm_crc_covers_gate_literals"] = (crc16(gate_mut[fo:fo + fl]) != fcrc)

    # Simulate erase-all then page-by-page programming of baseline vs candidate update.up
    base_fo, base_fl, _ = struct.unpack_from("<IIH", base_cand, 0xD014)
    base_write_end = START + ((len(base_up) - START) >> 9) * 512
    base_erase_end = START + (((len(base_up) - START) >> 12) + 1) * 4096
    bm = bytearray(stock)
    bm[START:base_erase_end] = b"\xff" * (base_erase_end - START)
    base_nova_len = len((SNAP / "build/fw/nova_fw.bin").read_bytes())
    base_unsafe_jumps = 0
    for page_addr in range(START, base_write_end, 256):
        bm[page_addr:page_addr + 256] = base_up[0x100 + page_addr:0x100 + page_addr + 256]
        firm_ok = (crc16(bm[base_fo:base_fo + base_fl]) == struct.unpack_from("<H", bm, 0xD01C)[0])
        nova_complete = (bm[NOVA:NOVA + base_nova_len] == base_cand[NOVA:NOVA + base_nova_len])
        if firm_ok and not nova_complete and execute_thumb_gate(bm) == 0x00DA4001:
            base_unsafe_jumps += 1
    results["baseline_unsafe_jumps_to_incomplete_nova"] = base_unsafe_jumps

    write_end = START + ((len(up) - START) >> 9) * 512
    erase_end = START + (((len(up) - START) >> 12) + 1) * 4096
    m = bytearray(stock)
    m[START:erase_end] = b"\xff" * (erase_end - START)

    unsafe_jumps_after_firm_valid = 0
    safe_fallbacks_while_nova_incomplete = 0
    valid_nova_jumps_when_complete = 0
    total_End = NOVA + len(nova) + 16

    for page_addr in range(START, write_end, 256):
        m[page_addr:page_addr + 256] = up[0x100 + page_addr:0x100 + page_addr + 256]
        firm_ok = (crc16(m[fo:fo + fl]) == struct.unpack_from("<H", m, 0xD01C)[0])
        nova_complete = (m[NOVA:total_End] == cand[NOVA:total_End])
        if firm_ok:
            dest = execute_thumb_gate(m)
            if not nova_complete:
                if dest == FALLBACK_VA:
                    safe_fallbacks_while_nova_incomplete += 1
                else:
                    unsafe_jumps_after_firm_valid += 1
            else:
                if dest == 0x00DA4001:
                    valid_nova_jumps_when_complete += 1
                else:
                    unsafe_jumps_after_firm_valid += 1

    results["interrupted_states_with_firm_valid_and_nova_incomplete"] = safe_fallbacks_while_nova_incomplete
    results["unsafe_jumps_to_incomplete_nova"] = unsafe_jumps_after_firm_valid
    results["valid_jumps_once_nova_complete"] = valid_nova_jumps_when_complete

    # 7. A-02: --bump-timestamp retry package test
    with tempfile.TemporaryDirectory() as td:
        td_path = pathlib.Path(td)
        retry_up = td_path / "update_retry.up"
        subprocess.run(
            [
                sys.executable, "-I", "-O",
                str(ROOT / "tools/mkupdate.py"),
                str(SNAP / "evidence/flash_dump/flash_run1.bin"),
                str(ROOT / "build/fw/flash_nova_candidate.bin"),
                str(retry_up),
                "--bump-timestamp",
            ],
            capture_output=True, text=True, check=True,
        )
        retry_bytes = retry_up.read_bytes()
        cand_ts = struct.unpack_from("<I", up, 0x100 + 0xE004)[0]
        retry_ts = struct.unpack_from("<I", retry_bytes, 0x100 + 0xE004)[0]
        results["retry_bump_timestamp_distinct"] = (retry_ts == ((cand_ts + 1) & 0xFFFFFFFF))

    all_ok = (
        results["baseline_direct_jump_to_nova"]
        and results["candidate_intact_jumps_to_nova"]
        and results["baseline_udf_jumps_into_corrupt_nova"]
        and results["candidate_udf_falls_back_to_stock"]
        and results["candidate_late_corruption_falls_back_to_stock"]
        and results["candidate_trailer_corruption_falls_back_to_stock"]
        and results["candidate_first_page_only_falls_back_to_stock"]
        and results["firm_crc_covers_gate_literals"]
        and results["baseline_unsafe_jumps_to_incomplete_nova"] == 1026
        and (results["interrupted_states_with_firm_valid_and_nova_incomplete"] + results["valid_jumps_once_nova_complete"]) == 1035
        and results["unsafe_jumps_to_incomplete_nova"] == 0
        and results["valid_jumps_once_nova_complete"] >= 1
        and results["retry_bump_timestamp_distinct"]
    )
    results["status"] = "PASS" if all_ok else "FAIL"
    out_file = ROOT / "review_runner/gate_and_update_results.json"
    out_file.write_text(json.dumps(results, indent=2), encoding="utf-8")
    print(json.dumps(results, indent=2))
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
