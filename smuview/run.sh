#!/bin/sh
# Start the SmuView build of smuview/build.sh with the HS5.
#
#   smuview/run.sh [smuview options]
#
# Without options it opens the first HS5 found (-d tiepie-hs5). Set
# SIGROK_FIRMWARE_DIR if the HS5 firmware is not in build/firmware or in
# the sigrok firmware directories.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
PREFIX=${PREFIX:-$ROOT/build/smuview-prefix}
if [ -z "${SIGROK_FIRMWARE_DIR:-}" ] && [ -d "$ROOT/build/firmware" ]; then
	export SIGROK_FIRMWARE_DIR="$ROOT/build/firmware"
fi
export DYLD_LIBRARY_PATH="$PREFIX/lib${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
export LD_LIBRARY_PATH="$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

if [ $# -eq 0 ]; then
	set -- -D -d tiepie-hs5
fi
exec "$PREFIX/bin/smuview" "$@"
