#!/usr/bin/env python3
"""Group RubDuck LV2 parameters into Zynthian encoder pages.

Zynthian shows four encoders per page, ordered by lv2:displayPriority on the
port group, then by each parameter's own priority. JUCE writes the TTL without
groups, so this pass adds them after the bundle is generated.
"""
import sys
from pathlib import Path

# group symbol, screen name, priority (higher pages come first)
GROUPS = [
    ("master", "Master", 90),
    ("filter", "Filter", 80),
    ("filterv2", "Filter v2", 70),
    ("envelope", "Envelope", 60),
    ("osc", "Oscillators", 50),
    ("delay", "Delay", 40),
    ("dist", "Distortion", 30),
    ("seq", "Sequencer", 20),
    ("range", "Range", 10),
]

# symbol -> (group, priority within the page, label or None to keep JUCE's)
PARAMS = {
    "volume": ("master", 40, None),
    "engine": ("master", 30, None),
    "source": ("master", 20, "Source"),
    "pattern": ("master", 10, None),
    "cutoff": ("filter", 30, None),
    "resonance": ("filter", 20, None),
    "modulation": ("filter", 10, None),
    "squelch": ("filterv2", 50, None),
    "drive": ("filterv2", 40, None),
    "modification": ("filterv2", 30, "Mod"),
    "tweak": ("filterv2", 20, None),
    "tweet": ("filterv2", 10, None),
    "attack": ("envelope", 30, None),
    "decay": ("envelope", 20, None),
    "accent": ("envelope", 10, None),
    "osc1": ("osc", 50, "Osc 1"),
    "osc2": ("osc", 40, "Osc 2"),
    "mix": ("osc", 30, "Mix"),
    "tune": ("osc", 20, None),
    "osc2double": ("osc", 10, "Osc2 x2"),
    "delaytime": ("delay", 30, "Dly Time"),
    "delaygain": ("delay", 20, "Dly Gain"),
    "delayfeedback": ("delay", 10, "Feedback"),
    "distgain": ("dist", 20, "Dist Gain"),
    "distdrive": ("dist", 10, "Dist Drive"),
    "playmode": ("seq", 30, "Play Mode"),
    "quantize": ("seq", 20, "Change"),
    "length32": ("seq", 10, "32 steps"),
    "rangestart": ("range", 20, "Range From"),
    "rangeend": ("range", 10, "Range To"),
}


def patch(text: str) -> str:
    if "plug:master\n" not in text:
        groups = []
        for symbol, name, priority in GROUPS:
            groups.append(
                f"plug:{symbol}\n"
                f"\ta pg:Group ;\n"
                f"\tlv2:name \"{name}\" ;\n"
                f"\tlv2:symbol \"{symbol}\" ;\n"
                f"\tlv2:displayPriority {priority} .\n"
            )
        anchor = "plug:output_group_1\n"
        if anchor not in text:
            raise SystemExit("output group anchor not found")
        text = text.replace(anchor, "\n".join(groups) + "\n" + anchor, 1)

    parts = text.split("\nplug:")
    head, blocks = parts[0], parts[1:]
    out = [head]
    for block in blocks:
        symbol = block.split("\n", 1)[0].strip()
        info = PARAMS.get(symbol)
        if info and "\ta lv2:Parameter ;" in block and "pg:group plug:" not in block:
            group, priority, label = info
            block = block.replace(
                "\ta lv2:Parameter ;",
                f"\ta lv2:Parameter ;\n"
                f"\tpg:group plug:{group} ;\n"
                f"\tlv2:displayPriority {priority} ;",
                1,
            )
            if label:
                # Only the parameter name, the first label in the block.
                old = block.split('rdfs:label "', 1)[1].split('"', 1)[0]
                block = block.replace(f'rdfs:label "{old}" ;', f'rdfs:label "{label}" ;', 1)
        out.append(block)
    return "\nplug:".join(out)


def main() -> None:
    path = Path(sys.argv[1])
    path.write_text(patch(path.read_text()))
    print(f"grouped {path}")


if __name__ == "__main__":
    main()
