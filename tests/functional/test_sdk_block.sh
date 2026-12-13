#!/bin/sh
set -eu

: "${TIEPIE_INCLUDE_DIR:?Set TIEPIE_INCLUDE_DIR to the directory containing libtiepie-hw.h}"
root=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
tmp=$(mktemp -d)
trap 'rm -f "$tmp/block" "$tmp/out" "$tmp/err" "$tmp/expected"; rmdir "$tmp"' EXIT HUP INT TERM

${CC:-cc} -std=c11 -Wall -Wextra -Wpedantic -Werror -I"$TIEPIE_INCLUDE_DIR" \
	"$root/examples/linux/hs5_sdk_block.c" "$root/tests/functional/mock_tiepie_block.c" \
	-o "$tmp/block"

"$tmp/block" 123 >"$tmp/out" 2>"$tmp/err"
printf 'sample,ch1_volts,ch2_volts\n0,0,0\n1,1,-1\n2,2,-2\n' >"$tmp/expected"
diff -u "$tmp/expected" "$tmp/out"
grep -q 'Sample rate: 500000 Hz; record length: 3' "$tmp/err"
grep -q 'set sample rate adjusted by SDK' "$tmp/err"
grep -q 'mock: closed 2' "$tmp/err"
grep -q 'mock: finalized' "$tmp/err"
if grep -q 'mock: generator opened' "$tmp/err"; then
	echo "Generator should not open without --awg" >&2; exit 1
fi

"$tmp/block" 123 --sample-rate 500000 --mark-start >"$tmp/out" 2>"$tmp/err"
diff -u "$tmp/expected" "$tmp/out"
grep -q 'Sample rate: 250000 Hz; record length: 3' "$tmp/err"
grep -q 'Requested sample rate: 500000 Hz' "$tmp/err"
awk '/^MARKER begin / { if (step != 0) exit 1; step=1; next }
	/^mock: acquisition start/ { if (step != 1) exit 1; step=2; next }
	/^MARKER end / { if (step != 2) exit 1; step=3 }
	END { if (step != 3) exit 1 }' "$tmp/err"
if grep -q 'mock: generator opened' "$tmp/err"; then
	echo "Marked acquisition opened generator" >&2; exit 1
fi

for value in 0 -2 nan inf invalid; do
	if "$tmp/block" 123 --sample-rate "$value" >"$tmp/out" 2>"$tmp/err"; then
		echo "Invalid rate should fail: $value" >&2; exit 1
	fi
	grep -q 'Sample rate must be finite and positive' "$tmp/err"
	test ! -s "$tmp/out"
done
if "$tmp/block" 123 --mark-start --mark-start >"$tmp/out" 2>"$tmp/err"; then
	echo "Duplicate option should fail" >&2; exit 1
fi
grep -q 'Invalid or duplicate option' "$tmp/err"

if MOCK_SCENARIO=acquisition-start-error "$tmp/block" 123 --mark-start >"$tmp/out" 2>"$tmp/err"; then
	echo "Failed acquisition start should fail" >&2; exit 1
fi
grep -q '^MARKER end ' "$tmp/err"
grep -q 'start acquisition failed' "$tmp/err"
grep -q 'mock: closed 2' "$tmp/err"
test ! -s "$tmp/out"

"$tmp/block" 123 --awg >"$tmp/out" 2>"$tmp/err"
diff -u "$tmp/expected" "$tmp/out"
grep -q 'Generator: sine 1000 Hz, amplitude 0.5 V (1 Vpp)' "$tmp/err"
grep -q 'mock: output on' "$tmp/err"
grep -q 'mock: generator stopped' "$tmp/err"
grep -q 'mock: closed 3' "$tmp/err"
awk '/mock: output on/ { on=1 } on && /mock: output off/ { off=1 }
	END { exit !(on && off) }' "$tmp/err"

for case in other-product unsafe-amplitude enable-error start-error poll-error interrupt disable-error; do
	if MOCK_SCENARIO="$case" "$tmp/block" 123 --awg >"$tmp/out" 2>"$tmp/err"; then
		echo "$case with --awg should fail" >&2; exit 1
	fi
	grep -q 'mock: finalized' "$tmp/err"
	if [ "$case" = other-product ]; then
		grep -q 'Selected device is not an HS5' "$tmp/err"
		if grep -q 'mock: generator opened' "$tmp/err"; then
			echo "Generator opened for wrong product" >&2; exit 1
		fi
	else
		grep -q 'mock: closed 3' "$tmp/err"
	fi
	case "$case" in
		enable-error|start-error|poll-error|interrupt)
			awk '/mock: output on/ { on=1 } on && /mock: output off/ { off=1 }
				END { exit !(on && off) }' "$tmp/err" ;;
		unsafe-amplitude)
			if grep -q 'mock: output on' "$tmp/err"; then
				echo "Unsafe generator settings were enabled" >&2; exit 1
			fi ;;
		disable-error) grep -q 'WARNING: could not confirm generator output is disabled' "$tmp/err" ;;
	esac
done

if MOCK_SCENARIO=init-error "$tmp/block" 123 >"$tmp/out" 2>"$tmp/err"; then
	echo "Initialization failure should fail" >&2; exit 1
fi
grep -q 'Cannot initialize SDK' "$tmp/err"
test ! -s "$tmp/out"

if "$tmp/block" 456 >"$tmp/out" 2>"$tmp/err"; then
	echo "Missing device should fail" >&2; exit 1
fi
grep -q 'No device found' "$tmp/err"
grep -q 'mock: finalized' "$tmp/err"
test ! -s "$tmp/out"

for case in pre pre-final no-timeout poll-error short; do
	if MOCK_SCENARIO="$case" "$tmp/block" 123 >"$tmp/out" 2>"$tmp/err"; then
		echo "$case should fail" >&2; exit 1
	fi
	test ! -s "$tmp/out"
	grep -q 'mock: closed 2' "$tmp/err"
	grep -q 'mock: finalized' "$tmp/err"
	if [ "$case" = poll-error ]; then
		grep -q 'mock: stopped' "$tmp/err"
	fi
done
echo "SDK block mock tests passed"
