# libsigrok drivers

Two drivers are kept here:

- `tiepie-hs5`: native USB driver for the Handyscope HS5 (macOS, Linux).
- `tiepie-sdk`: any TiePie instrument through the vendor's `libtiepie-hw`,
  loaded at run time (Linux, Windows).

They are kept as a patch series against a pinned upstream libsigrok
commit (`UPSTREAM`). This is the source of truth for the driver code and the
format used for upstream submission.

- `libsigrok/*.patch` — `git format-patch` output, applied in order.
- `UPSTREAM` — pinned libsigrok and sigrok-cli commits.
- `build.sh` — clones upstream, applies the patches, builds and installs
  libsigrok + sigrok-cli, and checks that `sigrok-cli -L` lists the driver.
- `RELEASE_README.md` — README shipped in CI release archives.

## Working on the driver

```sh
driver/build.sh                     # builds into build/prefix
cd build/ci/libsigrok               # patched clone, detached HEAD
git switch -c tiepie-hs5            # edit, build, commit
git format-patch -o ../../../driver/libsigrok \
  "$(. ../../../driver/UPSTREAM; echo $LIBSIGROK_COMMIT)"
```

Delete the old `driver/libsigrok/*.patch` before re-exporting so the series
matches the branch exactly. `build/` is ignored by git; only the patches are
versioned.

On macOS with the Command Line Tools 27 SDK, set
`SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX15.4.sdk`.

## CI and releases

`.github/workflows/build.yml` runs the Python tests, builds the macOS USB
tools and runs `build.sh` on macOS (Apple Silicon) and Linux for every push
and pull request. Pushing a tag `v*` publishes the two archives as a
pre-release. Firmware is never included; see `RELEASE_README.md`.

Status: see the [project README](../README.md#project-status).
