#!/usr/bin/env bash
# Collect one foreground saved-reconnect trace from a Jolla.
set -euo pipefail

phone="${1-}"
mode="${2:-warm}"
if [[ -z "$phone" || ( "$mode" != cold && "$mode" != warm ) || $# -gt 2 ]]; then
    printf 'Usage: %s user@jolla [cold|warm]\n' "$0" >&2
    exit 2
fi

ssh -T -- "$phone" "sh -s $mode" <<'JOLLA'
set -eu
config="${XDG_CONFIG_HOME:-$HOME/.config}/io.github.newuser124531/StorageM"
if [ ! -d "$config" ]; then
    printf '%s\n' 'Open Storage M and remember a sign-in before running this check.' >&2
    exit 1
fi

umask 077
trace="$config/reconnect-debug"
if ! mkdir "$trace"; then
    printf '%s\n' 'A trace directory already exists. Finish the other trace before retrying.' >&2
    exit 1
fi
trap 'rm -f "$trace/request" "$trace/request.tmp" "$trace/report"; rmdir "$trace"' EXIT
trap 'exit 130' HUP INT TERM
: > "$trace/report"
printf '%s\n' "$1" > "$trace/request.tmp"
mv "$trace/request.tmp" "$trace/request"

printf 'Ready for a %s run. Fully close and reopen Storage M now.\n' "$1"
printf '%s\n' 'Keep the app open and the phone unlocked. If needed, tap Retry saved sign-in.'

remaining=230
while ! grep -qx 'DRIVEFISH_RECONNECT_TRACE_DONE' "$trace/report"; do
    [ "$remaining" -gt 0 ] || break
    sleep 1
    remaining=$((remaining - 1))
done
grep -E '^DRIVEFISH_(RECONNECT|NODE_CACHE)_[A-Z_]+( ([A-Z0-9_]+|cold|warm))*$' "$trace/report" || true
if [ "$remaining" -eq 0 ] && ! grep -qx 'DRIVEFISH_RECONNECT_TRACE_DONE' "$trace/report"; then
    printf '%s\n' 'No complete trace arrived. Any recorded timings are shown above.' >&2
    exit 1
fi
JOLLA
