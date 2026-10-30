"""Map firmware subsystems: for each regex, list XIP/overlay functions referencing matching strings.
Reads Ghidra NovaExport output. Usage: py -I subsys.py <export_dir> <regex> [max]
"""
import collections
import csv
import re
import sys

exp, pat = sys.argv[1], re.compile(sys.argv[2], re.I)
limit = int(sys.argv[3]) if len(sys.argv) > 3 else 40
names = {}
with open(f"{exp}/functions.tsv", encoding="utf-8") as f:
    for r in csv.DictReader(f, delimiter="\t"):
        names[r["entry"]] = (r["name"], r["size"], r["callers"])
byfn = collections.defaultdict(list)
with open(f"{exp}/strings_xrefs.tsv", encoding="utf-8") as f:
    for r in csv.DictReader(f, delimiter="\t"):
        if not pat.search(r["string"] or ""):
            continue
        for ref in (r["referenced_from"] or "").split():
            fn = ref.split("@")[1]
            if fn != "?" and int(fn, 16) < 0x81F000 or int(fn if fn != "?" else "0", 16) >= 0xC0D000:
                byfn[fn].append(r["string"][:60])
for fn, ss in sorted(byfn.items(), key=lambda kv: -len(kv[1]))[:limit]:
    n = names.get(fn, ("?", "?", "?"))
    print(f"{fn} size={n[1]:>5} callers={n[2]:>3}  " + " | ".join(sorted(set(ss))[:4]))
