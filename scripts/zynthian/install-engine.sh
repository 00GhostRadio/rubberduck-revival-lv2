#!/bin/bash
# Register RubDuck Standalone as Zynthian engine "RD" (UI on VNC :1).
# LV2 headless stays as JV/RubDuck — both can coexist.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
UI=/zynthian/zynthian-ui
ZYNGINE="$UI/zyngine"
CM="$ZYNGINE/zynthian_chain_manager.py"
CFG=/zynthian/config/engine_config.json

install -m 644 "$ROOT/scripts/zynthian/zynthian_engine_rubduck.py" \
  "$ZYNGINE/zynthian_engine_rubduck.py"

# Import + engine2class entry (idempotent)
if ! grep -q 'zynthian_engine_rubduck' "$CM"; then
  sed -i 's/from zyngine.zynthian_engine_pianoteq import \*/from zyngine.zynthian_engine_pianoteq import *\nfrom zyngine.zynthian_engine_rubduck import */' "$CM"
fi
if ! grep -q '"RD": zynthian_engine_rubduck' "$CM"; then
  sed -i 's/"PT": zynthian_engine_pianoteq,/"PT": zynthian_engine_pianoteq,\n    "RD": zynthian_engine_rubduck,/' "$CM"
fi

# Must live in standalone_engine_info or the next LV2 rescan drops RD.
LV2PY="$ZYNGINE/zynthian_lv2.py"
if ! grep -q '"RD": \["RubDuck"' "$LV2PY"; then
  python3 - <<'PY'
from pathlib import Path
p = Path("/zynthian/zynthian-ui/zyngine/zynthian_lv2.py")
t = p.read_text()
old = '    \'MD\': ["MOD-UI", "MOD-UI - Plugin Host", "Special", "Language", True]\n}'
new = old[:-2] + ',\n    "RD": ["RubDuck", "RubDuck (Standalone UI)", "MIDI Synth", "Synth", True]\n}'
# source uses mixed quotes; match the MOD-UI line as stored
if '"RD": ["RubDuck"' in t:
    raise SystemExit(0)
needle = '"MD": ["MOD-UI", "MOD-UI - Plugin Host", "Special", "Language", True]'
if needle not in t:
    raise SystemExit("MOD-UI entry not found")
t = t.replace(needle, needle + ',\n    "RD": ["RubDuck", "RubDuck (Standalone UI)", "MIDI Synth", "Synth", True]', 1)
p.write_text(t)
PY
fi

python3 - <<'PY'
import json
path = "/zynthian/config/engine_config.json"
with open(path) as f:
    d = json.load(f)
d["RD"] = {
    "ID": "rubduck-standalone",
    "NAME": "RubDuck UI",
    "TITLE": "RubDuck (Standalone UI)",
    "TYPE": "MIDI Synth",
    "CAT": "Synth",
    "ENABLED": True,
    "INDEX": 10,
    "URL": "",
    "UI": "",
    "DESCR": "Rubber Duck H3O+ recreation with full JUCE UI on VNC :1. Headless LV2 remains as RubDuck (Jalv).",
    "QUALITY": 4,
    "COMPLEX": 3,
    "EDIT": 0,
}
with open(path, "w") as f:
    json.dump(d, f, indent=2)
    f.write("\n")
print("engine_config: RD enabled")
PY

echo "Installed. Restart Zynthian UI (webconf → reboot UI) then enable 'RubDuck (Standalone UI)' if needed."
echo "Headless LV2 remains: JV/RubDuck"
