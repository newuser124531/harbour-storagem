#!/usr/bin/env bash
# Only generated staging inputs need to be readable by the unprivileged RPM builder.
# The parent staging directory remains private, as do the original checkout and SDK cache.
set -euo pipefail
[ "$#" -eq 2 ] || { echo 'Usage: package-rpm-inputs.sh SOURCE_DIR RPM_DIR' >&2; exit 2; }
source_dir="$1"
rpm_dir="$2"
[ -d "$source_dir" ] && [ ! -L "$source_dir" ] && [ -d "$rpm_dir" ] && [ ! -L "$rpm_dir" ]
spec="$rpm_dir/harbour-drivefish-for-mega.spec"
[ -f "$spec" ] && [ ! -L "$spec" ]
name="$(basename "$source_dir")"
archive="$rpm_dir/$name.tar.bz2"
[ ! -e "$archive" ] && [ ! -L "$archive" ]
# The git archive and generated SDK notices/provenance can inherit umask 077.
# Preserve executable bits, and do not follow symlinks or alter the source checkout.
find "$source_dir" -type d -exec chmod 0755 {} +
find "$source_dir" -type f -exec chmod a+rX,go-w {} +
chmod 0755 "$rpm_dir"
chmod 0644 "$spec"
tar -cjf "$archive" -C "$(dirname "$source_dir")" "$name"
chmod 0644 "$archive"
