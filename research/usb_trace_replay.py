#!/usr/bin/env python3
"""Replay a private HS5 transfer file on macOS using the installed libusb."""

import argparse
import ctypes
import ctypes.util
from pathlib import Path
import struct
import sys
import time


MAGIC = b"HS5R"
VERSION = 1
RECORD_HEADER = struct.Struct("<BBBBHHII")
VENDOR_ID = 0x0E36
PRODUCT_ID = 0x001B
INTERFACE = 0
TIMEOUT_MS = 5000


def checked(result, operation, success=0):
    if result != success:
        raise RuntimeError(f"{operation} failed with libusb status {result}")
    return result


def read_exact(source, length, description):
    data = source.read(length)
    if len(data) != length:
        raise ValueError(f"truncated replay at {description}")
    return data


class Replayer:
    def __init__(self, library_path):
        self.libusb = ctypes.CDLL(str(library_path))
        self.context = ctypes.c_void_p()
        self.handle = None
        self.configure_signatures()

    def configure_signatures(self):
        self.libusb.libusb_init.argtypes = [ctypes.POINTER(ctypes.c_void_p)]
        self.libusb.libusb_init.restype = ctypes.c_int
        self.libusb.libusb_exit.argtypes = [ctypes.c_void_p]
        self.libusb.libusb_exit.restype = None
        self.libusb.libusb_open_device_with_vid_pid.argtypes = [
            ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint16
        ]
        self.libusb.libusb_open_device_with_vid_pid.restype = ctypes.c_void_p
        self.libusb.libusb_close.argtypes = [ctypes.c_void_p]
        self.libusb.libusb_close.restype = None
        self.libusb.libusb_claim_interface.argtypes = [
            ctypes.c_void_p, ctypes.c_int
        ]
        self.libusb.libusb_claim_interface.restype = ctypes.c_int
        self.libusb.libusb_release_interface.argtypes = [
            ctypes.c_void_p, ctypes.c_int
        ]
        self.libusb.libusb_release_interface.restype = ctypes.c_int
        self.libusb.libusb_reset_device.argtypes = [ctypes.c_void_p]
        self.libusb.libusb_reset_device.restype = ctypes.c_int
        self.libusb.libusb_set_interface_alt_setting.argtypes = [
            ctypes.c_void_p, ctypes.c_int, ctypes.c_int
        ]
        self.libusb.libusb_set_interface_alt_setting.restype = ctypes.c_int
        self.libusb.libusb_clear_halt.argtypes = [
            ctypes.c_void_p, ctypes.c_ubyte
        ]
        self.libusb.libusb_clear_halt.restype = ctypes.c_int
        self.libusb.libusb_control_transfer.argtypes = [
            ctypes.c_void_p, ctypes.c_uint8, ctypes.c_uint8,
            ctypes.c_uint16, ctypes.c_uint16, ctypes.POINTER(ctypes.c_ubyte),
            ctypes.c_uint16, ctypes.c_uint,
        ]
        self.libusb.libusb_control_transfer.restype = ctypes.c_int
        self.libusb.libusb_bulk_transfer.argtypes = [
            ctypes.c_void_p, ctypes.c_ubyte,
            ctypes.POINTER(ctypes.c_ubyte), ctypes.c_int,
            ctypes.POINTER(ctypes.c_int), ctypes.c_uint,
        ]
        self.libusb.libusb_bulk_transfer.restype = ctypes.c_int

    def open(self):
        checked(self.libusb.libusb_init(ctypes.byref(self.context)),
                "libusb init")
        self.handle = self.libusb.libusb_open_device_with_vid_pid(
            self.context, VENDOR_ID, PRODUCT_ID
        )
        if not self.handle:
            raise RuntimeError("Cannot open HS5 device 0e36:001b")
        checked(self.libusb.libusb_claim_interface(self.handle, INTERFACE),
                "claim interface")
        checked(self.libusb.libusb_set_interface_alt_setting(
            self.handle, INTERFACE, 1
        ), "select alternate setting 1")

    def close(self):
        if self.handle:
            self.libusb.libusb_release_interface(self.handle, INTERFACE)
            self.libusb.libusb_close(self.handle)
            self.handle = None
        if self.context:
            self.libusb.libusb_exit(self.context)
            self.context = ctypes.c_void_p()

    def reopen_interface(self):
        self.libusb.libusb_release_interface(self.handle, INTERFACE)
        self.libusb.libusb_close(self.handle)
        self.handle = self.libusb.libusb_open_device_with_vid_pid(
            self.context, VENDOR_ID, PRODUCT_ID
        )
        if not self.handle:
            raise RuntimeError("Cannot reopen HS5 after firmware reset")
        checked(self.libusb.libusb_claim_interface(self.handle, INTERFACE),
                "claim interface after firmware reset")
        checked(self.libusb.libusb_set_interface_alt_setting(
            self.handle, INTERFACE, 1
        ), "select alternate setting 1 after firmware reset")
        for endpoint in (0x01, 0x02, 0x04):
            checked(self.libusb.libusb_clear_halt(self.handle, endpoint),
                    f"clear halt on 0x{endpoint:02x}")

    def control(self, record, payload):
        _, _, request, _, value, index, _, _ = record
        buffer = (ctypes.c_ubyte * len(payload)).from_buffer_copy(payload)
        result = self.libusb.libusb_control_transfer(
            self.handle, 0x40, request, value, index, buffer,
            len(payload), TIMEOUT_MS
        )
        if result != len(payload):
            raise RuntimeError(f"control transfer returned {result}")
        if payload == b"\x00":
            time.sleep(1.0)
            self.reopen_interface()

    def bulk_out(self, endpoint, payload):
        buffer = (ctypes.c_ubyte * len(payload)).from_buffer_copy(payload)
        transferred = ctypes.c_int()
        checked(self.libusb.libusb_bulk_transfer(
            self.handle, endpoint, buffer, len(payload),
            ctypes.byref(transferred), TIMEOUT_MS
        ), f"bulk OUT 0x{endpoint:02x}")
        if transferred.value != len(payload):
            raise RuntimeError(
                f"bulk OUT 0x{endpoint:02x} transferred "
                f"{transferred.value} of {len(payload)} bytes"
            )

    def bulk_in(self, endpoint, length):
        buffer = (ctypes.c_ubyte * length)()
        transferred = ctypes.c_int()
        result = self.libusb.libusb_bulk_transfer(
            self.handle, endpoint, buffer, length,
            ctypes.byref(transferred), TIMEOUT_MS
        )
        if result != 0:
            raise RuntimeError(
                f"bulk IN 0x{endpoint:02x} failed with libusb status {result}"
            )
        if transferred.value != length:
            raise RuntimeError(
                f"bulk IN 0x{endpoint:02x} returned "
                f"{transferred.value} of {length} bytes"
            )
        return bytes(buffer)

    def replay(self, replay_path):
        completed = 0
        skipped_telemetry = 0
        with replay_path.open("rb") as source:
            if read_exact(source, len(MAGIC), "magic") != MAGIC:
                raise ValueError("invalid replay magic")
            version, count = struct.unpack(
                "<II", read_exact(source, 8, "header")
            )
            if version != VERSION or count == 0:
                raise ValueError("unsupported or empty replay")
            for ordinal in range(1, count + 1):
                record = RECORD_HEADER.unpack(read_exact(
                    source, RECORD_HEADER.size, f"record {ordinal}"
                ))
                kind, endpoint, _, _, _, _, payload_length, expected_length = record
                payload = read_exact(
                    source, payload_length, f"payload {ordinal}"
                )
                read_exact(source, expected_length, f"expectation {ordinal}")
                try:
                    if kind == 0:
                        self.control(record, payload)
                    elif endpoint == 0x88 and kind == 2:
                        skipped_telemetry += 1
                        continue
                    elif kind == 1 or kind == 3:
                        self.bulk_out(endpoint, payload)
                    elif kind == 2 or kind == 4:
                        self.bulk_in(endpoint, expected_length)
                    else:
                        raise ValueError(f"unknown replay kind {kind}")
                except RuntimeError as exc:
                    raise RuntimeError(
                        f"transfer {ordinal} (endpoint 0x{endpoint:02x}, "
                        f"kind {kind}): {exc}"
                    ) from exc
                completed += 1
            if source.read(1):
                raise ValueError("replay has trailing data")
        print(
            f"Replayed {completed} critical transfers; "
            f"skipped {skipped_telemetry} optional 0x88 reads"
        )


def find_libusb(explicit):
    if explicit:
        return explicit
    candidate = ctypes.util.find_library("usb-1.0")
    if candidate:
        return candidate
    homebrew = Path("/opt/homebrew/lib/libusb-1.0.dylib")
    if homebrew.exists():
        return homebrew
    raise FileNotFoundError("libusb 1.0 library not found")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--libusb", type=Path)
    parser.add_argument("replay", type=Path)
    args = parser.parse_args(argv)
    replayer = None
    try:
        replayer = Replayer(find_libusb(args.libusb))
        replayer.open()
        replayer.replay(args.replay)
    except (OSError, RuntimeError, ValueError) as exc:
        print(f"replay failed: {exc}", file=sys.stderr)
        return 1
    finally:
        if replayer:
            replayer.close()
    return 0


if __name__ == "__main__":
    sys.exit(main())
