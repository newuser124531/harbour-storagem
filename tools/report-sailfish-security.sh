#!/usr/bin/env bash
# Record device or SDK package revisions and the signing evidence available locally.
set -euo pipefail
export LC_ALL=C

printf '%s\n' 'Sailfish package revisions and security changelog entries'
while IFS= read -r package; do
    rpm -q "$package"
    rpm -q --changelog "$package" | grep -Ei 'CVE-|backport|security' || true
done < <(rpm -qa --qf '%{NAME}\n' | sort -u |
    grep -E '^(curl|libcurl[0-9]*(-devel)?|gstreamer1[.]0(-plugins-(base|good|bad|ugly))?)$')

printf '\n%s\n' 'Jolla repository key observed in signed 5.2.0.15 and 5.2.0.23 metadata' \
    'BE6885DC16FA9420BA2DA558CB2904D42F7DA79C'
printf '%s\n' 'Separate signer ID in the checked Jolla libcurl and GStreamer RPMs: 5B1E398947394F23'
printf '\n%s\n' 'Local RPM keyring entries for repository ID 2f7da79c and package ID 47394f23'
keys="$(rpm -qa 'gpg-pubkey' --qf '%{NAME}-%{VERSION}-%{RELEASE}\n' |
    grep -Ei '^gpg-pubkey-(2f7da79c|47394f23)-' || true)"
if [ -n "$keys" ]; then
    printf '%s\n' "$keys"
    gpg_command="$(command -v gpg || command -v gpg2 || true)"
    if [ -n "$gpg_command" ]; then
        key_home="$(mktemp -d)"
        trap 'rm -rf -- "$key_home"' EXIT
        while IFS= read -r key; do
            rpm -q --qf '%{DESCRIPTION}\n' "$key" > "$key_home/rpm-key.asc"
            printf '%s\n' "$key"
            "$gpg_command" --no-options --homedir "$key_home" --batch --with-colons \
                --with-fingerprint "$key_home/rpm-key.asc" |
                awk -F: '$1=="fpr" { print "Fingerprint: " $10 }' || true
        done <<< "$keys"
    fi
else
    printf '%s\n' 'No matching key entry in this RPM database.'
fi

printf '\n%s\n' 'Signature checks for retained Jolla curl and GStreamer RPMs'
found=false
for cache in /home/.zypp-cache/packages/jolla /var/cache/zypp/packages/jolla; do
    [ -d "$cache" ] || continue
    while IFS= read -r package; do
        found=true
        rpm -Kv "$package" || true
    done < <(find "$cache" -type f \( -name 'curl-*.rpm' -o -name 'libcurl*.rpm' \
        -o -name 'gstreamer1.0-*.rpm' \) | sort)
done
if [ "$found" = false ]; then
    printf '%s\n' 'No matching RPMs retained in the package cache.'
fi
