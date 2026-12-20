#!/bin/sh
# Read-only independent observation. No Secrets requests, no lock changes.
set -eu
PATH=/usr/bin:/bin
export PATH
[ "$(id -u)" != 0 ] || exit 2
state() {
    for path in /org/nemomobile/devicelock /devicelock; do
        reply=$(dbus-send --system --print-reply --reply-timeout=3000 \
            --dest=org.nemomobile.devicelock "$path" \
            org.nemomobile.lipstick.devicelock.state 2>/dev/null) || continue
        value=$(printf '%s\n' "$reply" | awk '$1=="int32" && NF==2 {print $2}')
        case "$value" in 0|1|2|3|4) echo "$value"; return;; esac
    done
    echo unknown
}
echo '===== GUI LOCK STATE OBSERVER ====='
echo 'Open MegaFish, create and store the fixture. Do not read or lock yet.'
[ -t 0 ] || { echo 'Interactive terminal required'; exit 2; }
printf 'Enter to start observation, or type skip: '
IFS= read -r answer
[ "$answer" != skip ] || { echo 'Observer skipped; lock enforcement unverified.'; exit 0; }
before=$(date +%s)
initial=$(state)
after=$(date +%s)
printf 'LOCK_SAMPLE before_s=%s after_s=%s state=%s\n' "$before" "$after" "$initial"
[ "$initial" = 0 ] || { echo "INCONCLUSIVE: initial lock state $initial (expected 0)"; exit 2; }
echo 'SELECT OBSERVE DEVICE LOCK IN THE APP NOW. When the app says ARMED, keep it unlocked for two more seconds, then lock.'
echo 'Leave locked until OBSERVER COMPLETE appears. Then unlock, read normally and delete.'
echo 'Times are phone Unix epoch seconds; state 0=unlocked, 1=locked.'
i=0
while [ "$i" -lt 45 ]; do
    before=$(date +%s)
    value=$(state)
    after=$(date +%s)
    printf 'LOCK_SAMPLE before_s=%s after_s=%s state=%s\n' "$before" "$after" "$value"
    i=$((i+1))
    sleep 1
done
echo 'OBSERVER COMPLETE: unlock normally. Capture the app report, then read and delete.'
echo 'A timed result needs matching independent lock samples. A suspended app or timing gap is inconclusive.'
