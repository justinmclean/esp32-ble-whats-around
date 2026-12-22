#!/usr/bin/env python3
"""Add products from Fieldwatch's signature catalogue to the app's list, firmware/src/rules.h.

    python3 tools/add_fieldwatch.py [--new]

Only what the list doesn't have is added, at the end of each section, so a rule already
there always stays as it is. Safe to run again: it then adds only what is new in the
catalogue. Prints what it added. --new downloads the catalogue again.

Source: github.com/OffGridPete/Fieldwatch, MIT (LICENSE-Fieldwatch), kept in build/names/.
Left out: Wi-Fi rules, address prefixes (oui.bin has those), makers of many kinds of thing,
police and surveillance equipment, and matches too short or too ordinary to trust ("Audi"
is in "LE AUDIO").
"""
import fnmatch
import json
import os
import re
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CACHE = os.path.join(ROOT, "build", "names", "fieldwatch.json")
LIST = os.path.join(ROOT, "firmware", "src", "rules.h")
RAW = "https://raw.githubusercontent.com/OffGridPete/Fieldwatch/HEAD/"
NAME_LEN = 27

# Fieldwatch's kinds, as the app's.
KINDS = {
    "HOME": "K_HOME", "VEHICLE": "K_CAR", "AUDIO": "K_EARBUDS", "CAMERA": "K_CAMERA",
    "WEARABLE": "K_WATCH", "HEALTH": "K_FITNESS", "LOCK": "K_HOME", "THERMOSTAT": "K_HOME",
    "FINDER": "K_TRACKER", "BEACON": "K_BEACON",
    "DRONE": "K_DRONE", "TWO_WAY": "K_RADIO", "MESH": "K_RADIO", "HACKING": "K_HACKING",
    "GLASSES": "K_GLASSES", "SIGNAGE": "K_SIGN", "ISP": "K_NETWORK", "OTHER": "K_OTHER",
}
SKIP_KINDS = {"LAW_ENFORCEMENT", "MILITARY", "SURVEILLANCE", "PHONE"}

# Products whose kind here differs from their Fieldwatch kind.
KIND_OF = {
    "K_PRINTER": ("Epson", "Brother", "HP", "Kodak", "Star Micronics", "Zebra"),
    "K_PAY": ("Square", "Stripe", "Ingenico"),
    "K_MEDIA": ("LG webOS TV", "LG appliance", "LG SC9S", "Vizio", "Samsung TV", "Platco", "Google Cast",
                "MartinLogan", "ION Audio", "Soundstream", "TARAMPS", "Yamaha AV", "VM-207", "Sonos",
                "Rockford Fosgate", "Marshall", "Altec", "Tribit"),
    "K_FITNESS": ("Concept2", "Keiser", "iFIT", "Life Fitness", "Zwift controller", "SRAM", "WHOOP",
                  "Movesense", "PlayerData", "Oura", "Polar"),
    "K_GAMING": ("Lighthouse", "Meta Quest", "Pokemon GO Plus"),
    "K_HOME": ("Furbo", "Ring", "Victron"),
    "K_INPUT": ("Logitech", "Apple Pencil"),
    "K_ACCESS": ("ASSA ABLOY",),                           # badges, readers, and phones used as a badge
    "K_GLASSES": ("Bee Pendant", "Friend Pendant", "Limitless Pendant", "Fieldy", "Omi", "Plaud Note",
                  "Pocket", "Hume"),
    "K_OTHER": ("Hobby BLE serial",),
    None: ("Ray-Ban / Meta glasses",),                     # its ID is on Quest headsets too: name only
}
KIND_BY_NAME = {n: k for k, names in KIND_OF.items() for n in names}

RENAME = {"ASSA ABLOY": "HID or Yale access", "AirTag / Find My": "Find My item",
          "Ray-Ban / Meta glasses": "Meta", "LG appliance": "LG speaker"}

# Makers of many things, or standards: too broad to give a kind.
BROAD = {"Amazon", "Amazon Sidewalk", "Apple audio", "Apple Device", "DJI", "Google", "Sony",
         "Microsoft Device", "Windows PC", "Fast Pair", "Exposure Notification", "HomeKit", "iBeacon",
         "BLE scale", "Google Find Hub", "DULT tracker"}
# Ordinary words and people's names.
SKIP_TEXT = {"august", "august*", "sensi", "sensi*", "lincoln", "genesis", "infiniti", "hover*", "hp u27 4k w????"}
SHORT_OK = {"jlab", "tapo", "dreo*"}
# Unrelated companies in the registers start with these words: go by the company ID only.
ID_ONLY = {"Ford", "Honda", "Hyundai", "Meta", "Sesame"}
MIN_LETTERS = 5          # for a name found anywhere, or with an open end


def fetch(name, path, new):
    if new or not os.path.exists(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        req = urllib.request.Request(RAW + name, headers={"User-Agent": "add_fieldwatch.py"})
        with urllib.request.urlopen(req, timeout=60) as r:
            data = r.read()
        with open(path, "wb") as f:
            f.write(data)
    return open(path, encoding="utf-8").read()


def name_rule(kind, text):
    """The pattern to match (* and ?), or None. A leading + marks one that may start at any word."""
    t = text.lower()
    if not t.isascii() or '"' in t or "\\" in t or t in SKIP_TEXT:
        return None
    t = t.replace("#", "?").replace("~", "?")            # these mean something on the list
    t = re.sub(r"^le[_-](?=.)", "", t)                   # sorting.h drops this from names
    if t in SHORT_OK:
        return "+" + t if kind == "NAME_CONTAINS" else t
    if kind == "NAME_CONTAINS":
        return "+" + t if len(re.sub("[^a-z0-9]", "", t)) >= MIN_LETTERS else None
    plain = re.sub(r"[*?]", "", t)
    if "*" in t or "?" in t:
        # Short is fine with a digit or a separator in it: "X3 *" isn't, "rove_*" is.
        if len(plain) < MIN_LETTERS and not (len(plain) >= 4 and re.search(r"[0-9_-]", plain)):
            return None
    elif len(plain) < 4:
        return None
    return t if t[0] not in "*?+" else None


def uuid16(u):
    """Only IDs the Bluetooth SIG hands out: products also squat on low numbers."""
    return u >= 0xFC00 or 0x1800 <= u <= 0x18FF


def c_text(t):
    return '"' + t.replace("?", "\\?") + '"'               # ?? starts a trigraph in C


def covered(pattern, ours):
    """Whether a name rule already on the list matches the names this one is for."""
    probe = pattern.lstrip("+").replace("*", "").replace("?", "0")
    wild = {"*": ".*", "?": ".", "#": "[0-9]", "~": "(?:(?<![a-z])|(?![a-z]))"}
    for p in ours:
        if p[0] == "+":
            if re.search(r"(?<![a-z0-9])" + re.escape(p[1:]), probe):
                return True
        elif re.fullmatch("".join(wild.get(c) or re.escape(c) for c in p), probe):
            return True
    return False


def main():
    new = "--new" in sys.argv[1:]
    cat = json.loads(fetch("dist/fieldwatch-signatures-v2.json", CACHE, new))
    licence = fetch("LICENSE", CACHE.replace("fieldwatch.json", "fieldwatch-LICENSE"), new)
    src = open(LIST, encoding="utf-8").read()

    # What the list has now.
    body = src[src.index("RULES[] = {"):]
    names = [n.replace("\\?", "?") for n in re.findall(r'\bname\("([^"]+)"', body)]
    s16 = {int(x, 16) for x in re.findall(r"\bservice\(0x([0-9A-Fa-f]+)", body)}
    s128 = [x.replace("\\?", "?") for x in re.findall(r'\bservice\("([^"]+)"', body)]
    makers = {int(i, 16): k for i, k in re.findall(r'\bmaker\(0x([0-9A-F]+), "[^"]+", (K_\w+)\)', body)}
    starts = {(int(i, 16), t) for i, t in re.findall(r'\bdata\(0x([0-9A-F]+), "([0-9a-f]*)"', body)}

    add = {"data": [], "services": [], "names": [], "makers": []}
    done, had = {}, set()
    for f in cat["fleets"]:
        if f["name"] in BROAD or f["kind"] in SKIP_KINDS or not f["enabled"] or not f["matchAny"]:
            continue
        kind = (KIND_BY_NAME[f["name"]] if f["name"] in KIND_BY_NAME else KINDS.get(f["kind"])) or "K_UNKNOWN"
        label = RENAME.get(f["name"], re.sub(r"\s*\(.*", "", f["name"]))
        label = label.encode("ascii", "ignore").decode().replace('"', "")[:NAME_LEN].strip()
        for r in f["rules"]:
            if not r["enabled"] or r["radio"] == "WIFI":
                continue
            k, text, where = r["kind"], r["text"].strip(), None
            if k in ("NAME_GLOB", "NAME_CONTAINS"):
                p = name_rule(k, r["text"])
                if not p:
                    continue
                if not covered(p, names):
                    names.append(p)
                    where, line = "names", f'name({c_text(p)}, {kind}, "{label}")'
            elif k == "SERVICE_UUID":
                h = text.replace("-", "").lower()
                if len(h) == 4 and uuid16(int(h, 16)):
                    if int(h, 16) not in s16:
                        s16.add(int(h, 16))
                        where, line = "services", f'service(0x{h.upper()}, "{label}", {kind})'
                elif len(h) == 32 and not h.endswith("00001000800000805f9b34fb"):
                    u = "-".join((h[:8], h[8:12], h[12:16], h[16:20], h[20:]))
                    if not any(fnmatch.fnmatchcase(u, x) for x in s128):
                        s128.append(u)
                        where, line = "services", f'service("{u}", "{label}", {kind})'
                else:
                    continue
            elif k in ("MANUFACTURER_ID", "MANUFACTURER_DATA"):
                p = re.sub("[^0-9a-f]", "", r["dataPrefixHex"].lower())
                c = r["companyId"]
                if c in (0, 0x004C, 0xFFFF) or len(p) > 24 or (not p and k != "MANUFACTURER_ID"):
                    continue
                if p:
                    # A maker with a kind on the list keeps it.
                    if (c, p) not in starts and makers.get(c, "K_UNKNOWN") == "K_UNKNOWN":
                        starts.add((c, p))
                        where, line = "data", f'data(0x{c:04X}, "{p}", "{label}", {kind})'
                elif label in ID_ONLY:
                    if (c, "") not in starts and c not in makers:
                        starts.add((c, ""))
                        where, line = "data", f'data(0x{c:04X}, "", "{label}", {kind})'
                elif c not in makers:
                    makers[c] = kind
                    where, line = "makers", f'maker(0x{c:04X}, "{label}", {kind})'
            else:
                continue
            if where:
                add[where].append(line)
                done.setdefault((kind, label), []).append(line)
            else:
                had.add(label)

    for where, lines in add.items():
        if not lines:
            continue
        # Longest first, so the most exact of two that start alike is the one that matches.
        if where == "data":
            lines.sort(key=lambda x: -len(x.split('"')[1]))
        text, row = f"  // From Fieldwatch, catalogue {cat['catalogVersion']}.\n", ""
        for x in lines:
            if row and len(row) + len(x) + 2 > 108:
                text, row = text + "  " + row + "\n", ""
            row += (" " if row else "") + x + ","
        end = f"  // ---- end of {where} ----"
        assert src.count(end) == 1, end
        src = src.replace(end, text + "  " + row + "\n" + end)
    with open(LIST, "w", encoding="utf-8") as f:
        f.write(src)
    with open(os.path.join(ROOT, "LICENSE-Fieldwatch"), "w", encoding="utf-8") as f:
        f.write(licence)

    kinds = {}
    for (k, label), lines in done.items():
        kinds.setdefault(k, []).append(label)
    for k in sorted(kinds, key=lambda x: -len(kinds[x])):
        print(f"{k} {len(kinds[k])}: " + ", ".join(sorted(kinds[k], key=str.lower)))
    print(f"added {len(done)} products, {sum(map(len, add.values()))} rules; "
          f"{len(had - {l for _, l in done})} products were already covered: " + ", ".join(sorted(had - {l for _, l in done}, key=str.lower)))


if __name__ == "__main__":
    main()
