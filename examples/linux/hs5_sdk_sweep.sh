#!/bin/sh
# Record one SDK session per setting with the root-free libusb recorder.
#
#   hs5_sdk_sweep.sh OUTDIR [GROUP...]
#
# Needs ./hs5-sdk-sweep (make) and research/libusb_record_preload.so in
# RECORDER (default ./libusb_record_preload.so). Each variant changes one
# setting from the baseline: 1 MS/s, 10,000 samples, 8 V, DC, timeout
# 0.1 s, generator 1 kHz sine 1 Vpp looped back to CH1 and CH2.
#
# Outputs per variant: NAME.usbrec (private USB recording, mode 0600),
# NAME.csv (SDK samples), NAME.log (requested/actual settings). Keep them
# out of the repository.
set -eu
out=${1:?usage: $0 OUTDIR [GROUP...]}
shift
groups=${*:-"info range coupling length pre res rate trigger awg"}
recorder=${RECORDER:-./libusb_record_preload.so}
base="awg=1"
umask 077
mkdir -p "$out"

run() {
	name=$1; shift
	printf '%-24s' "$name"
	if HS5_RECORD="$out/$name.usbrec" LD_PRELOAD="$recorder" \
			./hs5-sdk-sweep $base "$@" >"$out/$name.csv" 2>"$out/$name.log"; then
		echo ok
	else
		echo "FAILED ($(tail -n 1 "$out/$name.log"))"
	fi
	sleep 1
}

for g in $groups; do
	case $g in
	info)
		./hs5-sdk-sweep info 2>"$out/info.log" || true
		cat "$out/info.log" ;;
	range)
		run base
		for r in 0.2 0.4 0.8 2 4 20 40 80; do run "range1-$r" range1=$r; done
		for r in 0.2 0.4 0.8 2 4 20 40 80; do run "range2-$r" range2=$r; done ;;
	coupling)
		run cpl1-ac cpl1=ac
		run cpl2-ac cpl2=ac ;;
	length)
		for n in 1000 5000 10001 20000 50000 100000 1000000; do run "length-$n" length=$n; done
		run en2-0 en2=0 ;;
	pre)
		for p in 0.1 0.25 0.5 0.9; do run "pre-$p" pre=$p; done ;;
	res)
		for b in 8 12 14 16; do run "res-$b" res=$b; done
		run res-8-rate-500M res=8 rate=500e6 freq=1e6
		run res-12-rate-200M res=12 rate=200e6 freq=1e6 ;;
	rate)
		for r in 1e3 3e6 7e6 33.3e6; do run "rate-$r" rate=$r; done ;;
	trigger)
		# 0.8 V range and small hysteresis so the 1 Vpp loop-back crosses
		# both thresholds; T is the trigger timeout in seconds.
		t="range1=0.8 range2=0.8 hyst=0.01"
		run trig-ch1-rising trig=ch1 $t timeout=1
		run trig-ch1-rising-t10 trig=ch1 $t timeout=10
		run trig-ch1-rising-inf trig=ch1 $t timeout=-1
		run trig-ch1-falling trig=ch1 kind=falling $t timeout=1
		run trig-ch1-any trig=ch1 kind=any $t timeout=1
		run trig-ch1-level-0.75 trig=ch1 level=0.75 $t timeout=1
		run trig-ch1-level-0.25 trig=ch1 level=0.25 $t timeout=1
		run trig-ch1-hyst-0.1 trig=ch1 range1=0.8 range2=0.8 hyst=0.1 timeout=1
		run trig-ch2-rising trig=ch2 $t timeout=1
		run trig-ch1-pre-0.5 trig=ch1 pre=0.5 $t timeout=1
		run trig-ch1-pre-0.25-10k trig=ch1 pre=0.25 rate=1e7 $t timeout=1
		run trig-ch1-pre-0.5-len5000 trig=ch1 pre=0.5 length=5000 $t timeout=1
		run trig-ch1-rate-1e5 trig=ch1 rate=1e5 $t timeout=1
		run trig-ch1-8v-timeout trig=ch1 timeout=0.2 ;;
	awg)
		for a in 0.05 0.25 1 2 4 6 10; do run "awg-amp-$a" amp=$a; done
		for o in -1 0.5 1; do run "awg-offset-$o" offset=$o; done
		for f in 10 100 10e3 100e3 1e6 10e6; do run "awg-freq-$f" freq=$f; done
		for w in square triangle dc noise; do run "awg-wave-$w" wave=$w; done
		run awg-square-sym-0.25 wave=square sym=0.25
		run awg-off awg=0 ;;
	*)
		echo "unknown group $g" >&2; exit 2 ;;
	esac
done
