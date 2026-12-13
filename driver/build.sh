#!/bin/sh
# Build libsigrok with the tiepie-hs5 driver patches, plus sigrok-cli.
#
# Clones upstream at the pinned commits, applies driver/libsigrok/*.patch and
# installs into PREFIX (default: build/prefix). Used locally and by CI.
#
#   driver/build.sh [PREFIX]
#
# macOS: if the default SDK cannot link (seen with the CLT 27 SDK), set
# SDKROOT to an older SDK, e.g. .../SDKs/MacOSX15.4.sdk.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=${WORK:-$ROOT/build/ci}
PREFIX=${1:-$ROOT/build/prefix}
. "$ROOT/driver/UPSTREAM"

JOBS=$( (getconf _NPROCESSORS_ONLN || sysctl -n hw.ncpu) 2>/dev/null || echo 2)
mkdir -p "$WORK" "$PREFIX"

fetch() { # name url commit
	if [ ! -d "$WORK/$1/.git" ]; then
		git clone -q "$2" "$WORK/$1"
	fi
	git -C "$WORK/$1" fetch -q origin
	git -C "$WORK/$1" checkout -q --detach "$3"
	git -C "$WORK/$1" reset -q --hard "$3"
	git -C "$WORK/$1" clean -qfdx
}

fetch libsigrok "$LIBSIGROK_URL" "$LIBSIGROK_COMMIT"
git -C "$WORK/libsigrok" -c user.name=ci -c user.email=ci@localhost \
	am -q "$ROOT"/driver/libsigrok/*.patch

cd "$WORK/libsigrok"
./autogen.sh >/dev/null
./configure -q --prefix="$PREFIX" --disable-bindings --disable-java \
	--disable-python --disable-ruby
make -s -j"$JOBS"
make -s install
if ! grep -q 'HAVE_HW_TIEPIE_HS5 1' config.h; then
	echo "tiepie-hs5 driver was not enabled by configure" >&2
	exit 1
fi

fetch sigrok-cli "$SIGROK_CLI_URL" "$SIGROK_CLI_COMMIT"
cd "$WORK/sigrok-cli"
./autogen.sh >/dev/null
PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}" \
	./configure -q --prefix="$PREFIX"
make -s -j"$JOBS"
make -s install

# Smoke test: the driver is registered (no hardware needed).
LD_LIBRARY_PATH="$PREFIX/lib" DYLD_LIBRARY_PATH="$PREFIX/lib" \
	"$PREFIX/bin/sigrok-cli" -L | grep -q '^  tiepie-hs5 ' || {
	echo "tiepie-hs5 not listed by sigrok-cli -L" >&2
	exit 1
}
echo "Built libsigrok + sigrok-cli with tiepie-hs5 into $PREFIX"
