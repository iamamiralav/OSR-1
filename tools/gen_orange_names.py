#!/usr/bin/env python3
"""Writes orange_names.h: the names of the 200 FMini-1 factory presets (from the FMini source), so Blop can show them (v73)."""
import re, sys, pathlib
src = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "../fmini-1-main/firmware/src/eng_fmini_presets.h").read_text()
names = re.findall(r'^\s*\{"([^"]+)", \{', src, re.M)
assert len(names) == 200
out = ["/* made by tools/gen_orange_names.py: the 200 factory presets of the FMini-1 (v3.2.0 order: PAD KEYS BASS BRASS LEAD ARP PLUCK FX) */",
       "static const char *const ORANGE_NAME[200] = {"]
for i in range(0, 200, 4):
    out.append("    " + ", ".join('"%s"' % n for n in names[i:i+4]) + ",")
out.append("};")
out.append("static const uint8_t ORANGE_CAT_START[8] = {0, 37, 60, 81, 104, 146, 157, 177};   /* PAD KEYS BASS BRASS LEAD ARP PLUCK FX */")
pathlib.Path(__file__).resolve().parent.parent.joinpath("orange_names.h").write_text("\n".join(out) + "\n")
print("ok")
