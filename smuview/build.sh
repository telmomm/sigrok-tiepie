#!/bin/sh
# Build SmuView with TiePie support: libsigrok (with the tiepie-hs5 and
# tiepie-sdk drivers and the C++ bindings) and SmuView with the patches in
# smuview/patches, both at pinned upstream commits.
#
#   smuview/build.sh [PREFIX]
#
# Installs into PREFIX (default: build/smuview-prefix); the program is
# PREFIX/bin/smuview. See docs/smuview.md for the dependencies.
#
# PYTHON_EXECUTABLE selects the Python SmuView embeds (macOS default:
# Homebrew's python@3.12); WORK sets the work directory.
#
# macOS: if the default SDK cannot link (seen with the CLT 27 SDK), set
# SDKROOT to an older SDK, e.g. .../SDKs/MacOSX15.4.sdk.
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
WORK=${WORK:-$ROOT/build/smuview-ci}
PREFIX=${1:-$ROOT/build/smuview-prefix}
. "$ROOT/driver/UPSTREAM"
. "$ROOT/smuview/UPSTREAM"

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

CXXFLAGS_EXTRA=
CMAKE_EXTRA=
if [ "$(uname -s)" = Darwin ]; then
	BREW=$(brew --prefix)
	export PKG_CONFIG_PATH="$BREW/opt/glibmm@2.66/lib/pkgconfig:$BREW/opt/libsigc++@2/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
	# Some Command Line Tools ship an incomplete libc++ header directory
	# that shadows the SDK one: use the SDK headers then.
	if ! echo '#include <type_traits>' | c++ -x c++ -fsyntax-only - 2>/dev/null; then
		SDK=${SDKROOT:-$(xcrun --show-sdk-path)}
		CXXFLAGS_EXTRA="-nostdinc++ -isystem $SDK/usr/include/c++/v1"
	fi
	CMAKE_EXTRA="-DCMAKE_PREFIX_PATH=$BREW/opt/qt@5;$BREW/opt/qwt-qt5;$BREW/opt/boost
		-DPython_EXECUTABLE=${PYTHON_EXECUTABLE:-$BREW/opt/python@3.12/bin/python3.12}"
fi

fetch libsigrok "$LIBSIGROK_URL" "$LIBSIGROK_COMMIT"
git -C "$WORK/libsigrok" -c user.name=ci -c user.email=ci@localhost \
	am -q "$ROOT"/driver/libsigrok/*.patch
cd "$WORK/libsigrok"
./autogen.sh >/dev/null
./configure -q --prefix="$PREFIX" --enable-cxx --disable-java \
	--disable-python --disable-ruby CXXFLAGS="-g -O2 $CXXFLAGS_EXTRA"
make -s -j"$JOBS"
make -s install
for drv in TIEPIE_HS5 TIEPIE_SDK; do
	if ! grep -q "HAVE_HW_$drv 1" config.h; then
		echo "$drv driver was not enabled by configure" >&2
		exit 1
	fi
done
[ -f "$PREFIX/lib/pkgconfig/libsigrokcxx.pc" ] || {
	echo "libsigrok C++ bindings were not built (glibmm missing?)" >&2
	exit 1
}

fetch smuview "$SMUVIEW_URL" "$SMUVIEW_COMMIT"
git -C "$WORK/smuview" -c user.name=ci -c user.email=ci@localhost \
	am -q "$ROOT"/smuview/patches/*.patch
export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
# shellcheck disable=SC2086
cmake -S "$WORK/smuview" -B "$WORK/smuview/build" \
	-DCMAKE_BUILD_TYPE=RelWithDebInfo \
	-DCMAKE_INSTALL_PREFIX="$PREFIX" \
	-DCMAKE_INSTALL_RPATH="$PREFIX/lib" \
	-DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON \
	-DCMAKE_CXX_FLAGS="$CXXFLAGS_EXTRA" \
	$CMAKE_EXTRA >/dev/null
cmake --build "$WORK/smuview/build" -j"$JOBS"
cmake --install "$WORK/smuview/build" >/dev/null

echo "Built SmuView with TiePie support into $PREFIX"
echo "Run it with: smuview/run.sh"
