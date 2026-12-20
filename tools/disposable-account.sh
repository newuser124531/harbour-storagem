#!/usr/bin/env bash
# Disposable native authentication trial and GUI worker build; not production approved.
set -euo pipefail
umask 077
source "$(dirname "$0")/common.sh"
require python3
require ssh
choose_builder
case "$VERSION" in 0.0.3.1|0.0.3.2|0.0.3.3|0.0.4|0.0.4.1|0.0.4.2) ;; *) fail 'Unexpected MegaFish version.';; esac
mode="${1:-}"
case "$mode" in ""|--build-only|--gui-build) ;; *) fail 'Unknown mode.';; esac
target=megafish-disposable-account
if [ "$mode" = --gui-build ]; then target=megafish-live-worker; fi
clean_source
container=megafish-sdk-probe-verified-probe.KX1VS2
sdk_commit=76771e3b2603bbe0d1b61d0e70861e345ae96af5
qualified_hash=5fab66e13d996980117cdd18c97c1355691c2badbc32fe22e34d4d54e3df6cdc
qualified="$ROOT/.sdk-build/auth-v003.s6MiTE6M"
patch="$ROOT/third_party/patches/megafish-sdk-v10.22.0-strict-transport.patch"
[ "$IMAGE_ID" = sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008 ] || fail 'Unexpected builder image.'
[ "$(docker inspect --type container --format '{{.Image}}' "$container")" = "$IMAGE_ID" ] || fail 'Wrong retained container.'
[ "$(docker inspect --format '{{.State.Running}}' "$container")" = false ] || fail 'Existing builder is running.'
python3 - "$qualified_hash" <<'PY'
import json,sys
sys.path.insert(0,'tools')
from pin_auth_preview import derive,ROOT,PIN
p=derive(ROOT)
if PIN.is_symlink() or p!=json.loads(PIN.read_text()) or p['probe_sha256']!=sys.argv[1]:
    raise SystemExit('BLOCKED: qualified artifact or source evidence changed')
print('QUALIFIED SDK ARTIFACT: PASS (local integrity only)')
PY
bash tools/review-auth-foundation.sh
patch_sha="$(shasum -a 256 "$patch" | awk '{print $1}')"
work="/megafish-sdk-work/auth-v003-${patch_sha:0:16}"
mkdir -p "$ROOT/logs" "$ROOT/.sdk-build"
if [ "$mode" = --gui-build ]; then out="$(mktemp -d "$ROOT/.sdk-build/live.XXXXXXXX")"; else out="$(mktemp -d "$ROOT/.sdk-build/disposable.XXXXXXXX")"; fi
log="$ROOT/logs/disposable-build-$(date -u +%Y%m%d-%H%M%S).log"
started=0
finish(){
    rc=$?;trap - EXIT
    if [ "$started" = 1 ];then docker stop -t 2 "$container" >/dev/null 2>&1 || true;fi
    printf '\nBuild log: %s\nOutput: %s\nExit status: %s\n' "$log" "$out" "$rc"
    exit "$rc"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
# Copy an explicit allowlist only. No local account state, config, or logs.
files='auth-next/mega_backend.h auth-next/session.h
disposable-account/account_details.h disposable-account/live_activity.inc disposable-account/live_albums.inc disposable-account/live_backend.h disposable-account/live_cloud_actions.inc disposable-account/live_devices.inc disposable-account/live_security.inc disposable-account/live_management.inc disposable-account/live_file_requests.inc disposable-account/live_request_actions.inc disposable-account/live_sessions.inc disposable-account/live_media.inc disposable-account/live_sharing.inc disposable-account/live_upload_checkpoint.inc disposable-account/main.cpp disposable-account/target.cmake disposable-account/trial.h disposable-account/trial_test.cpp
drive-next/clipboard.h drive-next/download.h drive-next/drive.h drive-next/mega_drive.cpp drive-next/mega_drive.h drive-next/mega_metadata.h drive-next/mega_views.h drive-next/progress.h drive-next/upload.h drive-next/views.h
live-next/account_test.inc live-next/account_wire.h live-next/account_access.h live-next/plans.h live-next/cloud_actions.h live-next/device_centre.h live-next/drive_mount.inc live-next/transfer_batch.h live-next/main.cpp live-next/media_wire.h live-next/file_requests.h live-next/mirror_wire.h live-next/protocol.h live-next/protocol_test.cpp live-next/session_export.h live-next/session_list.h live-next/sharing.h live-next/sync_decision.h live-next/upload_checkpoint.h'
(cd "$ROOT/sdk-probe"; shasum -a 256 $files) > "$out/source-sha256.txt"
docker start "$container" >/dev/null
started=1
if [ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" != 0 ];then
    [ "$(docker inspect --format '{{range $name, $network := .NetworkSettings.Networks}}{{$name}}{{end}}' "$container")" = bridge ] || fail 'Unexpected builder networking.'
    docker network disconnect bridge "$container"
fi
[ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0 ] || fail 'Builder network not detached.'
trial="$work/disposable"
docker exec "$container" mkdir -p "$trial/auth-next" "$trial/drive-next" "$trial/disposable-account" "$trial/live-next"
for file in $files;do docker cp "$ROOT/sdk-probe/$file" "$container:$trial/$file";done
docker cp "$out/source-sha256.txt" "$container:$trial/source-sha256.txt"
docker cp "$qualified/source-sha256.txt" "$container:$trial/qualified-source-sha256.txt"
docker exec -i "$container" /bin/bash -s -- "$work" "$patch_sha" "$sdk_commit" "$qualified_hash" "$target" <<'BUILD' 2>&1 | tee "$log"
set -euo pipefail
umask 077
export LC_ALL=C GIT_OPTIONAL_LOCKS=0
work="$1";patch_sha="$2";sdk_commit="$3";qualified_hash="$4";target="$5"
case "$target" in megafish-disposable-account|megafish-live-worker) ;; *) exit 2;; esac
prefix=/megafish-sdk-work/prefix
sdk="$work/sdk";probe="$work/probe";build="$work/build";trial="$work/disposable"
export PKG_CONFIG_PATH="$prefix/lib/pkgconfig:$prefix/lib64/pkgconfig"
export CMAKE_PREFIX_PATH="$prefix"
# Require the previous successful build rather than rebuilding from scratch.
[ "$(cat "$work/sdk-ready")" = "$patch_sha" ]
[ "$(git -c safe.directory="$sdk" -C "$sdk" rev-parse HEAD)" = "$sdk_commit" ]
[ "$(git -c safe.directory=/input/sdk -C /input/sdk rev-parse HEAD)" = "$sdk_commit" ]
[ -z "$(git -c safe.directory=/input/sdk -C /input/sdk status --porcelain --untracked-files=normal)" ]
expected_status=$(printf ' M src/posix/net.cpp\n?? src/posix/megafish_tls_policy.h')
[ "$(git -c safe.directory="$sdk" -C "$sdk" status --porcelain --untracked-files=all)" = "$expected_status" ]
printf '%s  %s\n' "$patch_sha" "$work/strict-transport.patch" | sha256sum -c -
scratch="$(mktemp -d "$work/trial-review.XXXXXXXX")"
mkdir -p "$scratch/src/posix"
cp "$sdk/src/posix/net.cpp" "$sdk/src/posix/megafish_tls_policy.h" "$scratch/src/posix/"
(cd "$scratch";git apply --reverse "$work/strict-transport.patch")
cmp "$scratch/src/posix/net.cpp" /input/sdk/src/posix/net.cpp
[ ! -e "$scratch/src/posix/megafish_tls_policy.h" ]
rm -rf "$scratch"
(cd /input/archives;sha256sum -c <<'SUMS'
4cc0ccc324625b80b695fcd3dee63a66f1a460d3e51b71640cdbfc4cd1a3779c  cryptopp890.zip
adbdd8f16149e81ac6078a03aca6fc03b592b89ef7b5ed83841c086191be3349  libsodium-1.0.22.tar.gz
cb0d6dd2128d5a95bd242c6cc982a24fe608fa93da57b6b4ec763b0018c53e64  libuv-v1.53.0.tar.gz
SUMS
)
(cd "$probe";sha256sum -c "$trial/qualified-source-sha256.txt")
(cd "$trial";sha256sum -c source-sha256.txt)
printf '%s  %s\n' "$qualified_hash" "$build/megafish-auth-qualify" | sha256sum -c -
[ -f "$build/CMakeCache.txt" ]
grep -Fx 'Cflags: -I${includedir} -idirafter${includedir}/cryptopp' "$prefix/lib/pkgconfig/libcrypto++.pc"
for opt in USE_FREEIMAGE USE_FFMPEG USE_PDFIUM USE_READLINE USE_LIBUV ENABLE_MEDIA_FILE_METADATA ENABLE_SYNC ENABLE_CHAT MEGA_USE_WSUPLOAD;do grep -Fx "$opt:BOOL=OFF" "$build/CMakeCache.txt";done
grep -Fx 'USE_OPENSSL:BOOL=ON' "$build/CMakeCache.txt"
grep -Fq -- '-fstack-protector-strong' "$build/upstream/CMakeFiles/SDKlib.dir/flags.make"
echo '=== Native disposable workflow regression ==='
c++ -std=c++17 -O2 -Wall -Wextra -Werror "$trial/disposable-account/trial_test.cpp" -o "$trial/trial-test"
"$trial/trial-test"
c++ -std=c++17 -O2 -Wall -Wextra -Werror "$trial/live-next/protocol_test.cpp" -o "$trial/live-test"
"$trial/live-test"
# Inject a separate target; never alter the original source or its artifact pin.
# Reconfigure the original cached project on exit, including after failure.
restore_config(){
    rc=$?;trap - EXIT
    if ! cmake -S "$probe" -B "$build" -U CMAKE_PROJECT_MegaFishAuthQualification_INCLUDE;then rc=1;fi
    exit "$rc"
}
trap restore_config EXIT
cmake -S "$probe" -B "$build" -DCMAKE_PROJECT_MegaFishAuthQualification_INCLUDE="$trial/disposable-account/target.cmake"
cmake --build "$build" --target "$target" --parallel 4
binary="$build/$target"
readelf -h -lW -dW "$binary" > "$trial/elf-hardening.txt"
grep -Eq 'Machine:.*AArch64' "$trial/elf-hardening.txt"
grep -Eq 'Type:.*DYN' "$trial/elf-hardening.txt"
grep -Fq GNU_RELRO "$trial/elf-hardening.txt"
grep -Eq 'BIND_NOW|FLAGS_1.*NOW' "$trial/elf-hardening.txt"
grep -Eq 'GNU_STACK.*RW +0x' "$trial/elf-hardening.txt"
! grep -Eq '\((RPATH|RUNPATH)\)' "$trial/elf-hardening.txt"
ldd "$binary" | tee "$trial/runtime-dependencies.txt"
! grep -Eq 'not found|/megafish-sdk-work/|/tmp/|/input/' "$trial/runtime-dependencies.txt"
readelf --version-info --wide "$binary" > "$trial/elf-versions.txt"
awk '/Version needs section/ {needs=1;next} needs && /File: / {for(i=1;i<NF;i++) if($i=="File:") lib=$(i+1)} needs && /Name: / {for(i=1;i<NF;i++) if($i=="Name:") print lib "(" $(i+1) ")(64bit)"}' "$trial/elf-versions.txt" | sort -u > "$trial/version-caps.txt"
[ -s "$trial/version-caps.txt" ]
while IFS= read -r cap;do rpm -q --whatprovides "$cap" >/dev/null;done < "$trial/version-caps.txt"
# The CLI rejects noninteractive input; both workers reject root.
rc=0;if [ "$target" = megafish-live-worker ];then "$binary" --disposable-gui /tmp </dev/null || rc=$?;else "$binary" --disposable-account </dev/null || rc=$?;fi;[ "$rc" = 2 ]
printf '%s  %s\n' "$qualified_hash" "$build/megafish-auth-qualify" | sha256sum -c -
sha256sum "$binary" | awk '{print $1}' > "$trial/trial-sha256.txt"
echo 'DISPOSABLE WORKER BUILD AND HARDENING: PASS (no account used)'
BUILD
for file in elf-hardening.txt runtime-dependencies.txt elf-versions.txt version-caps.txt trial-sha256.txt;do docker cp "$container:$trial/$file" "$out/$file";done
docker cp "$container:$work/build/$target" "$out/trial"
sha="$(cat "$out/trial-sha256.txt")"
[[ "$sha" =~ ^[a-f0-9]{64}$ ]] || fail 'Invalid trial hash.'
[ "$(shasum -a 256 "$out/trial" | awk '{print $1}')" = "$sha" ] || fail 'Worker transfer integrity failure.'
docker stop -t 2 "$container" >/dev/null
started=0
# Build-only is available to inspect the candidate without entering credentials.
if [ "$mode" = --gui-build ];then
    mv "$out/trial" "$out/megafish-live-worker"
    python3 - "$out" "$IMAGE_ID" "$sdk_commit" "$patch_sha" "$qualified_hash" <<'PYCONTEXT'
import json,pathlib,sys
out,image,commit,transport,qualified=sys.argv[1:]
(pathlib.Path(out)/"build-context.json").write_text(json.dumps(dict(target="megafish-live-worker",builder_image_id=image,sdk_commit=commit,transport_patch_sha256=transport,qualified_sha256=qualified))+"\n")
PYCONTEXT
    python3 tools/pin_live_worker.py "$out"
    exit 0
fi
if [ "$mode" = --build-only ];then exit 0;fi
# Use one authenticated SSH connection for transfer and the interactive trial.
# The actual credential prompts and output are deliberately NOT recorded by tee.
phone="${MEGAFISH_DEVICE_SSH:?Set MEGAFISH_DEVICE_SSH to defaultuser@phone-host}"
control="$(mktemp -d /tmp/mfssh.XXXXXXXX)"
remote_dir=''
finish_phone(){
    rc=$?;trap - EXIT
    if [[ "$remote_dir" =~ ^/tmp/megafish-disposable-[a-zA-Z0-9]{8}$ ]];then
        ssh -o BatchMode=yes -o ControlPath="$control/s" "$phone" "rm -rf -- '$remote_dir'" >/dev/null 2>&1 || true
    fi
    ssh -o ControlPath="$control/s" -O exit "$phone" >/dev/null 2>&1 || true
    rm -rf "$control"
    printf '\nBuild log (no account data): %s\nOutput: %s\nTrial exit status: %s\n' "$log" "$out" "$rc"
    if [ "$rc" != 0 ];then printf '%s\n' 'Trial incomplete. Review and revoke any trial sessions in the official MEGA client.';fi
    exit "$rc"
}
trap finish_phone EXIT
ssh -M -N -f -o ControlPath="$control/s" -o ConnectTimeout=10 "$phone"
# One binary-only stream, fixed hash, freshly created exact directory.
remote_dir="$(ssh -T -o ControlPath="$control/s" "$phone" "set -eu; umask 077; test \"\$(id -u)\" != 0; test \"\$(uname -m)\" = aarch64; d=\$(mktemp -d /tmp/megafish-disposable-XXXXXXXX); cat > \"\$d/trial\"; printf '%s  %s\\n' '$sha' \"\$d/trial\" | sha256sum -c - >&2; chmod 700 \"\$d/trial\"; printf '%s\\n' \"\$d\"" < "$out/trial")"
# Reject anything except the exact directory format; never interpolate arbitrary SSH output.
if ! [[ "$remote_dir" =~ ^/tmp/megafish-disposable-[a-zA-Z0-9]{8}$ ]];then remote_dir='';fail 'Unexpected device staging path.';fi
ssh -T -o ControlPath="$control/s" "$phone" "umask 077; cat > '$remote_dir/caps'" < "$out/version-caps.txt"
remote=$(cat <<'REMOTE'
set -eu
umask 077
dir=$1; sha=$2
[ "$(id -u)" != 0 ]
[ -d "$dir" ] && [ ! -L "$dir" ]
[ "$(stat -c %u:%a "$dir")" = "$(id -u):700" ]
printf "%s  %s\n" "$sha" "$dir/trial" | sha256sum -c -
while IFS= read -r cap;do rpm -q --whatprovides "$cap" >/dev/null || { echo "Missing device ABI: $cap";exit 1;};done < "$dir/caps"
echo "DEVICE ABI: PASS"
state=$(stty -g)
cleanup(){ stty "$state" 2>/dev/null || true;rm -rf -- "$dir"; }
trap cleanup EXIT
trap "exit 130" INT
trap "exit 143" TERM
trap "exit 129" HUP
env -i PATH=/usr/bin:/bin "$dir/trial" --disposable-account
REMOTE
)
case "$remote" in *\'*) fail 'Unexpected remote script quoting.';;esac
ssh -tt -o ControlPath="$control/s" "$phone" "bash -c '$remote' bash $remote_dir $sha"
