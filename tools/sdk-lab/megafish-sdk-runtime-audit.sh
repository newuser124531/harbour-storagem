#!/usr/bin/env bash
# Read-only ABI and package-signature evidence from the successful SDK experiment.
# No package installation, downloads, SDK execution, or compilation.
set -euo pipefail
umask 077
cd "$HOME/Developer/megafish"
container=megafish-sdk-probe-verified-probe.KX1VS2
image=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008
expected=e99bc4d7371b156d9514b713b34d60f37a97c050af8c68129045f6e44a8aef6a
out="$PWD/.sdk-build/verified-probe.KX1VS2"
for cmd in docker python3 shasum; do command -v "$cmd" >/dev/null; done
test "$(docker inspect --type container --format '{{.Image}}' "$container")" = "$image"
test "$(cat "$out/container-name.txt")" = "$container"
test "$(shasum -a 256 "$out/megafish-sdk-probe" | awk '{print $1}')" = "$expected"
test "$(docker inspect --format '{{.State.Running}}' "$container")" = false
report="$(mktemp -d "$PWD/.sdk-build/runtime-audit.XXXXXX")"
finish() {
    rc=$?
    trap - EXIT
    docker stop -t 2 "$container" >/dev/null 2>&1 || true
    printf '\nRetained container: %s\nAudit directory: %s\nExit status: %s\n' "$container" "$report" "$rc"
    exit "$rc"
}
trap finish EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
docker start "$container" >/dev/null
if [ "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" != 0 ]; then
    test "$(docker inspect --format '{{range $name, $network := .NetworkSettings.Networks}}{{$name}}{{end}}' "$container")" = bridge
    docker network disconnect bridge "$container"
fi
test "$(docker inspect --format '{{len .NetworkSettings.Networks}}' "$container")" = 0
binary=/megafish-sdk-work/mega-build/megafish-sdk-probe
test "$(docker exec "$container" sha256sum "$binary" | awk '{print $1}')" = "$expected"
docker exec "$container" env LC_ALL=C readelf -W -h -l -d -V "$binary" > "$report/elf.txt"
# Generate an exact device-side RPM capability inventory from the actual ELF.
# This checks version nodes advertised by RPM, not every individual ELF symbol.
python3 - "$report/elf.txt" "$out/runtime-dependencies.txt" "$report/device-audit.sh" <<'PY'
import pathlib, re, sys
elf, ldd, dest = map(pathlib.Path, sys.argv[1:])
text = elf.read_text()
assert re.search(r'Machine:\s+AArch64', text), 'Unexpected ELF architecture'
needed = set(re.findall(r'\(NEEDED\).*?\[([^\]]+)\]', text))
assert needed, 'No dynamic requirements found'
# Include the previously reported transitive dependencies as an inventory.
needed.update(re.findall(r'^\s*(\S+\.so(?:\.\d+)*)\s+=>\s+/', ldd.read_text(), re.M))
interp = re.search(r'Requesting program interpreter:\s*([^\]]+)\]', text)
assert interp and interp.group(1) == '/lib/ld-linux-aarch64.so.1', 'Unexpected ELF interpreter'
assert 'not found' not in ldd.read_text(), 'Unresolved builder dependency'
needs = text.split('Version needs section', 1)
assert len(needs) == 2, 'No version requirements found'
versions = set()
lib = None
for line in needs[1].splitlines():
    match = re.search(r'\bFile:\s+(\S+)\s+Cnt:', line)
    if match:
        lib = match.group(1)
    match = re.search(r'\bName:\s+(\S+)\s+Flags:', line)
    if match:
        assert lib, 'Unassociated version requirement'
        versions.add((lib, match.group(1)))
assert versions, 'No version nodes parsed'
needed.update(lib for lib, ver in versions)
for token in needed | {v for _, v in versions}:
    assert re.fullmatch(r'[A-Za-z0-9_.+\-]+', token), 'Unexpected ELF requirement token'
capabilities = [f'{lib}()(64bit)' for lib in sorted(needed)]
capabilities += [f'{lib}({ver})(64bit)' for lib, ver in sorted(versions)]
script = '''#!/usr/bin/env bash
# Inventory only; no install, network access or execution of the SDK.
set -u
export LC_ALL=C
echo '=== Device / target architecture ==='
uname -m
if [ -r /etc/os-release ]; then cat /etc/os-release; fi
if [ "$(uname -m)" != aarch64 ]; then
    echo 'BLOCKED: expected aarch64'; exit 1
fi
if ! command -v rpm >/dev/null 2>&1; then
    echo 'BLOCKED: rpm not available'; exit 1
fi
if [ ! -e /lib/ld-linux-aarch64.so.1 ]; then
    echo 'UNRESOLVED: ELF interpreter /lib/ld-linux-aarch64.so.1'
else
    echo 'ELF interpreter present'
fi
echo '=== Required runtime libraries and ELF version nodes ==='
matched=0
unresolved=0
while IFS= read -r requirement; do
    if provider=$(rpm -q --whatprovides "$requirement" 2>/dev/null); then
        matched=$((matched + 1))
        case "$requirement" in
            *'()(64bit)') printf 'PRESENT: %s -> %s\\n' "$requirement" "$provider" ;;
        esac
    else
        unresolved=$((unresolved + 1))
        printf 'UNRESOLVED: %s\\n' "$requirement"
    fi
done <<'REQUIREMENTS'
''' + '\n'.join(capabilities) + '''
REQUIREMENTS
printf 'RPM capabilities matched: %s; unresolved: %s\\n' "$matched" "$unresolved"
if [ "$unresolved" = 0 ] && [ -e /lib/ld-linux-aarch64.so.1 ]; then
    echo 'RPM ABI INVENTORY: PASS (metadata only; SDK not executed)'
else
    echo 'RPM ABI INVENTORY: INCONCLUSIVE (missing capability or RPM metadata)'
fi
'''
dest.write_text(script)
print(f'Generated device inventory: {len(needed)} SONAMEs, {len(versions)} ELF version nodes.')
PY

echo '=== Reference builder capability inventory ==='
docker exec -i "$container" /bin/bash -s < "$report/device-audit.sh" | tee "$report/builder-abi.txt"
echo '=== Builder RPM signature evidence (no changes to keys) ==='
docker exec -i "$container" /bin/bash -s <<'AUDIT' | tee "$report/builder-signatures.txt"
set -u
export LC_ALL=C
rpm -q gpg-pubkey --qf '%{NAME}-%{VERSION}-%{RELEASE}\n' || true
# Do not print repository URLs/configuration, which could contain credentials.
cache=/home/.zypp-cache/packages/jolla
count=0
if [ -d "$cache" ]; then
    while IFS= read -r -d '' package; do
        count=$((count + 1))
        rpm -K "$package" || true
    done < <(find "$cache" -type f \( -name 'c-ares-*.rpm' -o -name 'cmake-*.rpm' -o -name 'icu-*.rpm' -o -name 'libicu-devel-*.rpm' -o -name 'libcurl-devel-*.rpm' -o -name 'openssl-devel-*.rpm' -o -name 'sqlite-devel-*.rpm' -o -name 'zlib-devel-*.rpm' -o -name 'libnghttp2-devel-*.rpm' -o -name 'libpsl-devel-*.rpm' \) -print0)
fi
printf 'Cached candidate RPMs examined: %s\n' "$count"
if [ "$count" = 0 ]; then
    echo 'RPM SIGNATURE AUDIT: INCONCLUSIVE (packages not retained in cache)'
else
    echo 'Inspect the signature results above; this does not authenticate a signing key.'
fi
AUDIT
printf '\n=== Copy the following entire block into the Jolla terminal (normal user) ===\n\n'
printf "bash <<'MEGAFISH_DEVICE_AUDIT'\n"
cat "$report/device-audit.sh"
printf 'MEGAFISH_DEVICE_AUDIT\n'
