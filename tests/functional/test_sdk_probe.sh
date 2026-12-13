#!/bin/sh
set -eu

: "${TIEPIE_INCLUDE_DIR:?Set TIEPIE_INCLUDE_DIR to the directory containing libtiepie-hw.h}"
root=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -f "$tmp/probe" "$tmp/out" "$tmp/err"; rmdir "$tmp"' EXIT HUP INT TERM

${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -I"$TIEPIE_INCLUDE_DIR" \
	"$root/examples/linux/hs5_sdk_probe.c" "$root/tests/functional/mock_tiepie_probe.c" \
	-o "$tmp/probe"

"$tmp/probe" --list-only >"$tmp/out" 2>"$tmp/err"
grep -q 'SDK: libtiepie-hw 1.5.7' "$tmp/out"
grep -q 'Device: Mock HS5' "$tmp/out"
grep -q 'Serial number: 123' "$tmp/out"
grep -q 'Product ID:' "$tmp/out"
grep -q 'mock: closed 1' "$tmp/err"
grep -q 'mock: finalized' "$tmp/err"
if grep -q 'mock: can open\|mock: opened scope' "$tmp/err" ||
		grep -q 'Analog channels' "$tmp/out"; then
	echo "List-only mode queried or opened the scope" >&2
	exit 1
fi

"$tmp/probe" >"$tmp/out" 2>"$tmp/err"
grep -q 'Analog channels: 2' "$tmp/out"
grep -q 'block stream' "$tmp/out"
grep -q 'mock: opened scope' "$tmp/err"
grep -q 'mock: closed 2' "$tmp/err"

if MOCK_SERIAL_ERROR=1 "$tmp/probe" --list-only >"$tmp/out" 2>"$tmp/err"; then
	echo "Failed serial read should fail" >&2; exit 1
fi
grep -q 'read device serial number failed' "$tmp/err"
grep -q 'mock: closed 1' "$tmp/err"
grep -q 'mock: finalized' "$tmp/err"

if "$tmp/probe" --unknown >"$tmp/out" 2>"$tmp/err"; then
	echo "Unknown option should fail" >&2; exit 1
fi
grep -q 'Usage:' "$tmp/err"
if grep -q 'mock: finalized' "$tmp/err"; then
	echo "SDK initialized for invalid arguments" >&2; exit 1
fi
echo "SDK probe mock tests passed"
