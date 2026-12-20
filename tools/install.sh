#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
require python3
clean_source
rpm="$(python3 tools/release_meta.py verify)"
printf 'Verified package: %s\n' "$rpm"
if command -v open >/dev/null 2>&1; then open -R "$rpm"; fi
printf 'This only reveals the verified RPM. Install through Harpoon after private publication, or transfer it manually.\n'
