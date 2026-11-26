#!/usr/bin/env python3
"""Keep Zynthian from dropping RubDuck's continuous knobs.

JUCE exposes parameters as LV2 patch properties, not control ports.
Zynthian reads a 'drawbar' field for every float knob. The control-port
parser stores it; the property parser sets the variable and then forgets
it. The missing key raises KeyError and the knob never reaches a page.
Lists and toggles still show, which is why only Engine, Source, Mod,
Tweak and the oscillator choices appeared.

Zynthian updates overwrite zyngine/zynthian_lv2.py. Run this again after
an update, then: systemctl restart zynthian
"""
from pathlib import Path

PATH = Path("/zynthian/zynthian-ui/zyngine/zynthian_lv2.py")
NEEDLE = "            'filter': filter,\n            'is_bypass': is_bypass,"
INSERT = "            'filter': filter,\n            'drawbar': drawbar,\n            'is_bypass': is_bypass,"


def main() -> None:
    text = PATH.read_text()
    if NEEDLE not in text:
        if text.count("'drawbar': drawbar") >= 2:
            print("already patched")
            return
        raise SystemExit(f"anchor not found in {PATH}")
    # Control ports already store drawbar. Only the property dict matches.
    index = text.rfind(NEEDLE)
    PATH.write_text(text[:index] + INSERT + text[index + len(NEEDLE) :])
    print(f"patched {PATH}")


if __name__ == "__main__":
    main()
