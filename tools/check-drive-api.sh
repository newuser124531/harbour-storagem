#!/usr/bin/env bash
# Compile-check the new development-only drive adapter against the pinned SDK.
# Does not change any pinned qualification inputs or link an authenticated worker.
set -euo pipefail
source "$(dirname "$0")/common.sh"
require c++
sdk="${DRIVEFISH_SDK_SOURCE_DIR:-$ROOT/.deps/mega-sdk}"
bash tools/review-auth-foundation.sh
c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only -isystem "$sdk/include" "$ROOT/sdk/drive/mega_drive.cpp"
c++ -std=c++17 -Wall -Wextra -Werror -fsyntax-only -isystem "$sdk/include" "$ROOT/sdk/worker/main.cpp"
echo 'MEGA drive and live worker API declarations: PASS (compile-only, no account access)'
