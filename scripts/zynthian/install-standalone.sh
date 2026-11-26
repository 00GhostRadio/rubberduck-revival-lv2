#!/bin/bash
# Install built Standalone into /opt/rubduck and helper script.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD="${1:-$ROOT/build-ui}"
SRC=$(find "$BUILD/plugin" -type f -path '*/Standalone/RubDuck' 2>/dev/null | head -1)
if [[ -z "$SRC" ]]; then
    echo "Standalone binary not found under $BUILD/plugin" >&2
    exit 1
fi
install -d /opt/rubduck
install -m 755 "$SRC" /opt/rubduck/RubDuck
install -m 755 "$ROOT/scripts/zynthian/rubduck-standalone.sh" /usr/local/bin/rubduck-standalone
echo "installed /opt/rubduck/RubDuck"
echo "run: rubduck-standalone start"
