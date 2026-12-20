#!/usr/bin/env bash
# Use the actual target Qt parser, not a regex or a newer host Qt dialect.
set -euo pipefail
cd "$(dirname "$0")/.."
root="${1:-qml}"
test -f "$root/harbour-drivefish-for-mega.qml"
test -f "$root/StartupError.qml"
version="$(pkg-config --modversion Qt5Qml)"
test "$version" = 5.6.3
headers="$(qmake -qt=5 -query QT_INSTALL_HEADERS)"
private="$(find "$headers/QtQml" -name qqmljsparser_p.h -print -quit)"
test -n "$private"
module="$(dirname "$(dirname "$private")")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
c++ -std=c++11 -fPIC -O2 -Wall -Wextra \
    $(pkg-config --cflags Qt5Qml Qt5Core) \
    -isystem "$module" -isystem "$(dirname "$module")" \
    -isystem "$headers/QtCore/$version" -isystem "$headers/QtCore/$version/QtCore" \
    tests/qml_syntax.cpp -o "$work/qml-syntax" $(pkg-config --libs Qt5Qml Qt5Core)
"$work/qml-syntax" "$root"
