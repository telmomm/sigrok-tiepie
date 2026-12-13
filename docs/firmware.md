# Firmware

The HS5 cannot work without two images supplied by the host each time it is
powered:

| File | What it is | Size | Loaded |
|---|---|---|---|
| `tiepie-hs5-fx2.fw` | 8051 firmware for the Cypress EZ-USB FX2 USB controller | 10,162 bytes | during `scan`, via the EZ-USB `0xA0` vendor request; the device then reconnects |
| `tiepie-hs5-fpga.bin` | FPGA configuration | 230,913 bytes | during `open`, over bulk endpoint `0x02` |

Both images are TiePie's property. **This project does not distribute them**
and does not accept them in issues or pull requests. As with other sigrok
drivers (`sigrok-fwextract-*`), you extract them yourself from TiePie's SDK.

## Extracting

```sh
curl -LO https://download.tiepie.com/Library/libtiepie-hw/libtiepie-1.5.7.debian_bookworm_x86_64.tar.gz
mkdir sdk && tar -xzf libtiepie-1.5.7.debian_bookworm_x86_64.tar.gz -C sdk
python3 research/tiepie_sdk_fw_extract.py sdk/libtiepie-hw.so.1.5.7 ~/hs5-firmware
```

The script only parses the library file; nothing from the SDK is executed,
so it also works on macOS. It writes the two files with mode `0600` and
prints only offsets, sizes and digests. It does not run or install anything.

Expected checksums (SDK 1.5.7):

| File | SHA-256 |
|---|---|
| `libtiepie-1.5.7.debian_bookworm_x86_64.tar.gz` | `f73d831f36846607da36111ebb6768cebc77346cd915a239fe1392cbe68ebc05` |
| `libtiepie-hw.so.1.5.7` | `a47aaba226d74cbbece961e42810667fa25db71ffd4428411d1ca264a50ca7d0` |
| `tiepie-hs5-fx2.fw` | `e8bb31fa9ba6776a6694bf3997ae60bb2ab989df1df53f9016a64e0b036ec796` |
| `tiepie-hs5-fpga.bin` | `30ce21123222823f86f24d918b40b0192498a12446b9bf9bddef38f93d9558d1` |

Other SDK versions are not supported by the extractor: it refuses an FPGA
image whose digest does not match.

## Where libsigrok looks for it

libsigrok searches `SIGROK_FIRMWARE_DIR` first, then its built-in firmware
directories (for example `<prefix>/share/sigrok-firmware`). Either set the
variable or copy both files there.

## How the images were identified

`libtiepie-hw.so` stores device images as zlib streams. FX2 images are in a
binary Intel HEX layout; the HS5 image is the only one whose RAM contains the
HS5 USB device descriptor. The FPGA image matches, byte for byte, the payload
the SDK sends on endpoint `0x02` in recorded Linux sessions. The resulting
pair was then used on macOS to bring an HS5 from power-up to acquisition.
