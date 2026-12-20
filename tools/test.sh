#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "$0")/common.sh"
require python3
for script in tools/*.sh tools/sdk-lab/*.sh; do bash -n "$script"; done
python3 -m unittest discover -s tests -v
printf '\nHost source and tooling checks passed. These do not compile Qt/MEGA or test the phone.\n'
