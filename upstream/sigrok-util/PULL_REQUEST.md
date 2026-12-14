sigrok-fwextract-tiepie-hs5: New tool for the TiePie Handyscope HS5

The libsigrok `tiepie-hs5` driver (pull request: <link>) needs two files
that can't be redistributed: the Cypress FX2 firmware and the FPGA
bitstream of the TiePie Handyscope HS5. This tool extracts both from
TiePie's freely downloadable Linux library, libtiepie-hw 1.5.7:

    $ sigrok-fwextract-tiepie-hs5 libtiepie-hw.so.1.5.7
    saved 10162 bytes to tiepie-hs5-fx2.fw
    saved 230913 bytes to tiepie-hs5-fpga.bin

libtiepie-hw stores its device images as zlib streams. The FX2 images are
in binary Intel HEX records, and the tool picks the one whose RAM holds the
HS5 device descriptor. It identifies the FPGA bitstream by its length and
SHA-256. It needs only the Python standard library.

Tested on the library from the TiePie Linux SDK 1.5.7. The extracted files
are identical to the images the SDK sends to the instrument (checked
against a USB trace), and the libsigrok driver works with them on Linux
and macOS.

A man page is included, in the style of the other extraction tools.
