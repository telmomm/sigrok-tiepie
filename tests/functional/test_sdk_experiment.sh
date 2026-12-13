#!/bin/sh
set -eu

: "${TIEPIE_INCLUDE_DIR:?Set TIEPIE_INCLUDE_DIR to the directory containing libtiepie-hw.h}"
root=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -f "$tmp/experiment" "$tmp/out" "$tmp/err"; rmdir "$tmp"' EXIT HUP INT TERM

${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -I"$TIEPIE_INCLUDE_DIR" \
	"$root/examples/linux/hs5_sdk_experiment.c" "$root/tests/functional/mock_tiepie_experiment.c" \
	-o "$tmp/experiment"

for op in get-rate get-range; do
	"$tmp/experiment" 123 "$op" >"$tmp/out" 2>"$tmp/err"
	grep -q 'SDK status: 0' "$tmp/err"
	awk '/^MARKER begin / { if (step != 0) exit 1; step=1; next }
		/^mock: get / { if (step != 1) exit 1; step=2; next }
		/^MARKER end / { if (step != 2) exit 1; step=3 }
		END { if (step != 3) exit 1 }' "$tmp/err"
	if grep -q 'mock: set ' "$tmp/err"; then
		echo "Read operation changed settings" >&2; exit 1
	fi
done

"$tmp/experiment" 123 set-range 4 >"$tmp/out" 2>"$tmp/err"
grep -q 'mock: set range' "$tmp/err"
grep -q 'returned value: 4' "$tmp/err"
MOCK_SCENARIO=adjusted "$tmp/experiment" 123 set-rate 500000 >"$tmp/out" 2>"$tmp/err"
grep -q 'WARNING: SDK adjusted' "$tmp/err"

for case in wrong-product operation-error; do
	if MOCK_SCENARIO="$case" "$tmp/experiment" 123 set-rate 500000 >"$tmp/out" 2>"$tmp/err"; then
		echo "$case should fail" >&2; exit 1
	fi
	grep -q 'mock: closed 1' "$tmp/err"
	grep -q 'mock: finalized' "$tmp/err"
	if [ "$case" = wrong-product ] && grep -q 'mock: set rate' "$tmp/err"; then
		echo "Wrong device was configured" >&2; exit 1
	fi
done
for value in 0 -2 nan inf invalid; do
	if "$tmp/experiment" 123 set-rate "$value" >"$tmp/out" 2>"$tmp/err"; then
		echo "Invalid value should fail: $value" >&2; exit 1
	fi
	grep -q 'Requested value must be finite and positive' "$tmp/err"
done
echo "SDK experiment mock tests passed"
