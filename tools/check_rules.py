#!/usr/bin/env python3
"""Check the app's list, firmware/src/rules.h, for rules that give the wrong kind.

    python3 tools/check_rules.py

The log on the SD card only holds devices that were Unknown, so it can't show a device put
in the wrong kind. This looks for those: it runs every name and ID in Fieldwatch's catalogue
(see add_fieldwatch.py), and some everyday names, through the app's own matching. Prints
each one that comes out as a different kind and fails if there are any.
"""
import json
import os
import re
import subprocess
import sys

from add_fieldwatch import BROAD, CACHE, KIND_BY_NAME, KINDS, RAW, ROOT, SKIP_KINDS, fetch


# Everyday names, and the kind each should be.
NAMES = {
    "Carol's iPhone": "Phones", "Oscar": "Unknown", "Card 12": "Unknown", "Table lamp": "Unknown",
    "Husband": "Unknown", "Broadband-5G": "Unknown", "FireTV": "TVs and speakers",
    "[TV] Samsung Q60": "TVs and speakers", "Living Room TV": "TVs and speakers",
    "Galaxy Watch6 (A1B2)": "Watches", "Smartwatch": "Watches", "Xiaomi Smart Band 8": "Watches",
    "MiBand4": "Watches", "Band7": "Watches", "Galaxy Tab S9": "Tablets", "Tab-A7": "Tablets",
    "Car Kit": "Vehicles", "My Car": "Vehicles", "Pebble Time 1A2B": "Watches",
    "WF-1000XM4": "Earbuds, headphones", "Galaxy S23": "Phones", "Xbox Controller": "Games",
    "Smart Plug": "Home appliances", "JBL Flip 5": "TVs and speakers", "HB_860012345678": "Vehicles",
    "TLD2-D_1849": "Vehicles", "XRS-370C_4038": "Radios, mesh", "QHM-0CFC": "Home appliances",
    "EarFun Air Pro 4+": "Earbuds, headphones", "JLab GO Pop ANC": "Earbuds, headphones", "Zoomo": "Vehicles",
    " GOFAR ": "Vehicles", "FineVu_GX1000CLD_371F6F": "Vehicles", "B&O": "TVs and speakers",
    "Pioneer_Z410": "Vehicles", "Bass BP1 Pro": "Earbuds, headphones", "TimoTwo": "Other gear",
    "TANK M1 PRO": "Watches", "Pocket Link CTH2-09": "Vehicles",
    "RV_Alpha_57B82D": "Vehicles", "Rouge G4": "Fitness, health", "RT12100-B62021": "Home appliances",
    "BLE EF1220 ": "Earbuds, headphones",
    "P T EN 80CE35": "Beacons", "SR mini": "Fitness, health", "NODE-BT-212719": "Home appliances",
    "RW403B-N5298": "Printers, scanners", "ADMSW0424S": "Watches", "AXTRO3_EB7F": "Watches",
    "Easyconn_LE-460C": "Vehicles", "Aerpro-le": "Vehicles",
    "tymesh1759482571": "Home appliances", "ArioTK": "Vehicles",
    "SMU********000437": "Other gear",
    "ASR-VTO6531F687": "Door access", "AIR3DELUXEHSW53D": "Earbuds, headphones",
}
# Differences from Fieldwatch that are right for this app, by product: the kinds to allow.
FINE = {
    "Ring": {"Home appliances"}, "Furbo": {"Home appliances"},      # kept with doorbells and pet things
    "Sennheiser": {"TVs and speakers"},                              # its soundbars
    "Ray-Ban / Meta glasses": {"Games", "Glasses, AI recorders"},
    "Axon": {"Other gear"},                                          # tasers, docks and body cameras
}


def main():
    src = open(os.path.join(ROOT, "firmware", "src", "sorting.h"), encoding="utf-8").read()
    ids = re.search(r"enum Kind.*?\{(.*?)K_NKIND", src, re.S).group(1).replace("\n", " ").split(",")
    label = dict(zip((x.strip() for x in ids), re.findall(r'"([^"]+)"', src[src.index("KIND[] = {"):src.index("KIND_RGB")])))
    exe = os.path.join(ROOT, "build", "clue")
    subprocess.run(["c++", "-std=c++17", "-Wno-unused-function", "-o", exe, os.path.join(ROOT, "tools", "clue.cpp")], check=True)

    clues = [("N " + n, "everyday name", {k}) for n, k in NAMES.items()]
    for f in json.loads(fetch("dist/fieldwatch-signatures-v2.json", CACHE, False))["fleets"]:
        if f["name"] in BROAD or f["kind"] == "PHONE" or not f["enabled"] or not f["matchAny"]:
            continue                                     # many kinds of thing: nothing to compare
        kind = None if f["kind"] in SKIP_KINDS else KIND_BY_NAME[f["name"]] if f["name"] in KIND_BY_NAME else KINDS.get(f["kind"])
        want = {label[kind or "K_UNKNOWN"]} | FINE.get(f["name"], set())
        for r in f["rules"]:
            k, t = r["kind"], r["text"].strip()
            if not r["enabled"] or r["radio"] == "WIFI":
                continue
            h = t.replace("-", "").lower()
            if k in ("NAME_GLOB", "NAME_CONTAINS"):
                c = "N " + r["text"].replace("*", "").replace("?", "0")
            elif k == "SERVICE_UUID":
                c = "S " + h if len(h) == 4 else "U " + "-".join((h[:8], h[8:12], h[12:16], h[16:20], h[20:]))
            elif k in ("MANUFACTURER_ID", "MANUFACTURER_DATA") and r["companyId"] not in (0, 0x004C, 0xFFFF):
                c = f"C {r['companyId']:04X} " + re.sub("[^0-9A-Fa-f]", "", r["dataPrefixHex"])[:48]
            else:
                continue
            if len(c) > 3 and c.isascii():
                clues.append((c, f["name"], want))

    out = subprocess.run([exe], input="".join(c + "\n" for c, _, _ in clues), capture_output=True, text=True, check=True).stdout.splitlines()
    assert len(out) == len(clues)
    wrong, unknown = {}, 0
    for (c, who, want), line in zip(clues, out):
        kind, maker, by = line.split("|", 2)
        if kind in want:
            continue
        if kind == "Unknown" and who != "everyday name":
            unknown += 1                                 # not on the list: missed, not wrong
        else:
            wrong[(who, c)] = f"{who}: {c[2:]!r} is {kind}" + (f' by "{by}"' if by else " by its ID") + f", not {' or '.join(sorted(want))}"
    print("\n".join(wrong.values()))
    print(f"{len(clues)} clues: {len(clues) - len(wrong) - unknown} right, {unknown} not on the list, {len(wrong)} wrong")
    return bool(wrong)


if __name__ == "__main__":
    sys.exit(main())
