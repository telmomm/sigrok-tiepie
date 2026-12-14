# Upstream submissions

Patch series prepared for the upstream projects, each with the text of its
pull request (`PULL_REQUEST.md`; the first line is the title). They are
separate from `driver/` and `smuview/`, which this repository builds:

| Directory | Upstream | Contents |
|---|---|---|
| [`libsigrok/`](libsigrok/) | [sigrokproject/libsigrok](https://github.com/sigrokproject/libsigrok) | `tiepie-hs5` driver only, as two commits (skeleton, implementation), plus its README.devices entry |
| [`sigrok-util/`](sigrok-util/) | [sigrokproject/sigrok-util](https://github.com/sigrokproject/sigrok-util) | `sigrok-fwextract-tiepie-hs5` and its man page |
| [`smuview/1-smuscript-fixes/`](smuview/1-smuscript-fixes/) | [knarfS/smuview](https://github.com/knarfS/smuview) | Two SmuScript fixes, independent of the rest |
| [`smuview/2-scope-screen/`](smuview/2-scope-screen/) | [knarfS/smuview](https://github.com/knarfS/smuview) | Config keys, control views, generator view, scope screen |

The `tiepie-sdk` driver is not submitted: it loads TiePie's proprietary
library, which sigrok does not depend on.

## Differences from `driver/` and `smuview/`

- libsigrok: the four `tiepie-hs5` patches are merged into two commits. The
  only code changes are line wrapping (at most about 80 columns).
- SmuView: the same code, split into reviewable commits and two pull
  requests.

## Base commits

| Upstream | Base |
|---|---|
| libsigrok | `0bc2487778e660f4d3116729b6f4aee2b1996bb0` (as in `driver/UPSTREAM`) |
| sigrok-util | `249b79d` (master on 2026-12-14) |
| SmuView | `1a98415669b2006f53606e003461e0c4994ee3af` (as in `smuview/UPSTREAM`) |

## How to submit

For each upstream project:

```sh
# 1. Fork the project on GitHub, then:
git clone https://github.com/<you>/libsigrok.git && cd libsigrok
git checkout -b tiepie-hs5 0bc2487778e660f4d3116729b6f4aee2b1996bb0
git am /path/to/sigrok-tiepie/upstream/libsigrok/*.patch
git rebase origin/master          # if upstream has moved on; fix conflicts
git push -u origin tiepie-hs5
# 2. Open a pull request from that branch, with PULL_REQUEST.md as text.
```

- **libsigrok** and **sigrok-util** take pull requests on GitHub, or
  patches on the sigrok-devel mailing list (`git send-email`). Open both
  together and link them to each other: replace `<link>` in the texts.
  The project also keeps device pages on the sigrok wiki
  (https://sigrok.org/wiki/Supported_hardware). A page for the HS5 with
  photos, the firmware extraction steps and the limitations helps the
  review.
- **SmuView**: open `1-smuscript-fixes` first, because it is small and
  independent. Then open `2-scope-screen`, mentioning the libsigrok pull
  request.

Before pushing, build each branch once more against the current upstream:
`driver/build.sh` and `smuview/build.sh` show the build commands used here.
