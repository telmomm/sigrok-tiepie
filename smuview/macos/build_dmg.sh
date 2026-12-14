#!/bin/sh
# Build a macOS installer (DMG) of SmuView with TiePie support.
#
#   smuview/macos/build_dmg.sh
#
# Uses SmuView's own macOS packaging (ci/scripts/macos in the pinned SmuView
# commit): Python from python.org embedded as a framework, macdeployqt for
# Qt and the other libraries, ad-hoc code signing. libsigrok and SmuView are
# built with the patches of this repository by smuview/build.sh.
#
# The result is dist/SmuView-<version>-tiepie-<arch>.dmg. It contains no
# TiePie firmware: users put the two images in ~/.local/share/sigrok-firmware
# (see docs/firmware.md).
#
# Needs the Homebrew packages of docs/smuview.md and network access (for
# python.org). Set SDKROOT as for smuview/build.sh if linking fails.
set -eu

ROOT=$(cd "$(dirname "$0")/../.." && pwd)
WORK=${WORK:-$ROOT/build/smuview-dmg}
INSTALL_DIR=$WORK/install
PYTHON_VERSION=${PYTHON_VERSION:-3.14.3}
PYTHON_ABI_VERSION=${PYTHON_VERSION%.*}
FRAMEWORK=$INSTALL_DIR/Frameworks/Python.framework/Versions/$PYTHON_ABI_VERSION
. "$ROOT/smuview/UPSTREAM"

mkdir -p "$WORK" "$ROOT/dist"
if [ ! -d "$WORK/smuview/.git" ]; then
	git clone -q "$SMUVIEW_URL" "$WORK/smuview"
fi
git -C "$WORK/smuview" fetch -q origin
git -C "$WORK/smuview" checkout -q --detach "$SMUVIEW_COMMIT"

# install_name_tool from the Command Line Tools leaves binaries with an
# invalid signature, which arm64 macOS refuses to run: sign them again.
mkdir -p "$WORK/shim"
cat > "$WORK/shim/install_name_tool" <<'SHIM'
#!/bin/sh
xcrun install_name_tool "$@" || exit
for last; do :; done
codesign --force --sign - "$last" 2>/dev/null || true
SHIM
chmod +x "$WORK/shim/install_name_tool"
PATH=$WORK/shim:$PATH
export PATH

# 1. Relocatable Python framework from python.org (SmuView's script).
if ! "$FRAMEWORK/bin/python$PYTHON_ABI_VERSION" --version >/dev/null 2>&1; then
	rm -rf "$INSTALL_DIR/Frameworks/Python.framework"
	INSTALL_DIR=$INSTALL_DIR PYTHON_VERSION=$PYTHON_VERSION \
		bash "$WORK/smuview/ci/scripts/macos/install_python.sh"
fi

# 2. libsigrok (TiePie drivers, C++ bindings) and patched SmuView.
WORK=$WORK PYTHON_EXECUTABLE=$FRAMEWORK/bin/python$PYTHON_ABI_VERSION \
	"$ROOT/smuview/build.sh" "$INSTALL_DIR"

# 3. App bundle and DMG (SmuView's script, run from $WORK as in its CI).
cd "$WORK"
rm -rf build_dmg ./*.dmg
# shellcheck disable=SC1091
. "$WORK/smuview/build/ci/scripts/config_version.sh"
SV_VERSION_STRING="$SV_VERSION_STRING-tiepie"
export SV_TITLE SV_BIN_NAME SV_VERSION_STRING
INSTALL_DIR=$INSTALL_DIR PYTHON_VERSION=$PYTHON_VERSION BREW_QT_VERSION=qt@5 \
	bash "$WORK/smuview/ci/scripts/macos/build_dmg.sh"

APP="$WORK/build_dmg/$SV_TITLE.app"
FRAMEWORKS="$APP/Contents/Frameworks"
BREW_LIB="$(brew --prefix)/lib"

# Mach-O files that dyld loads (not object files or static archives).
loadable() {
	find "$APP" -type f | while IFS= read -r f; do
		file -b "$f" | grep -Eq 'Mach-O.*(executable|shared library|bundle)' &&
			echo "$f"
	done
}

# @rpath dependencies with no file of that name in the bundle.
missing_rpath_deps() {
	loadable | while IFS= read -r f; do
		otool -L "$f" | awk '$1 ~ /^@rpath\// { print $1 }' |
		while IFS= read -r dep; do
			name=${dep#@rpath/}
			[ -n "$(find "$APP" -name "$(basename "$name")" | head -1)" ] ||
				echo "$name"
		done
	done | sort -u
}

# 4. macdeployqt misses libraries that are only referenced through @rpath
#    (e.g. libbrotlicommon from libbrotlidec): copy them from Homebrew.
for pass in 1 2 3; do
	missing=$(missing_rpath_deps)
	[ -n "$missing" ] || break
	for name in $missing; do
		[ -f "$BREW_LIB/$name" ] || continue
		echo "Adding $name"
		cp "$BREW_LIB/$name" "$FRAMEWORKS/$name"
		chmod u+w "$FRAMEWORKS/$name"
		install_name_tool -id "@executable_path/../Frameworks/$name" \
			"$FRAMEWORKS/$name"
	done
done

# 5. No library may come from Homebrew or /Library on the user's Mac, and
#    every @rpath library must be in the bundle.
external_deps() {
	loadable | while IFS= read -r f; do
		# A library's own id looks like a dependency: skip it.
		self=$(otool -D "$f" 2>/dev/null | grep -v ':$' || true)
		otool -L "$f" | grep -v ':$' | awk '{ print $1 }' |
		while IFS= read -r dep; do
			printf '%s\n' "$self" | grep -qxF "$dep" && continue
			case $dep in
			/opt/homebrew/*|/usr/local/*|/Library/Frameworks/*|"$ROOT"/*)
				echo "$f: $dep" ;;
			esac
		done
	done
}
external_deps > "$WORK/external-deps.txt"
missing_rpath_deps | sed 's/^/missing in the bundle: /' >> "$WORK/external-deps.txt"
if [ -s "$WORK/external-deps.txt" ]; then
	echo "External libraries referenced by the bundle:" >&2
	cat "$WORK/external-deps.txt" >&2
	exit 1
fi

# 6. Started from Finder (no options), open the HS5 rather than the welcome
#    tab; re-sign after the changes. The DMG gets an Applications link for
#    drag-and-drop installation.
WRAPPER="$APP/Contents/MacOS/$SV_BIN_NAME"
perl -pi -e 's/^exec /[ \$# -eq 0 ] && set -- -d tiepie-hs5\nexec /' "$WRAPPER"
grep -q 'set -- -d tiepie-hs5' "$WRAPPER"
loadable | while IFS= read -r f; do
	codesign --force --sign - --timestamp=none "$f"
done
codesign --force --sign - --timestamp=none "$FRAMEWORKS/Python.framework"
codesign --force --sign - --timestamp=none "$APP"
codesign --verify --deep --strict "$APP"

DMG="$ROOT/dist/$SV_TITLE-$SV_VERSION_STRING-$(uname -m).dmg"
rm -f "$WORK/$SV_TITLE-$SV_VERSION_STRING.dmg" "$DMG"
rm -rf "$WORK/dmg_root"
mkdir "$WORK/dmg_root"
cp -R "$APP" "$WORK/dmg_root/"
ln -s /Applications "$WORK/dmg_root/Applications"
hdiutil create -volname "$SV_TITLE $SV_VERSION_STRING" \
	-srcfolder "$WORK/dmg_root" -fs APFS -format UDZO -ov "$DMG" >/dev/null
echo "Built $DMG"
