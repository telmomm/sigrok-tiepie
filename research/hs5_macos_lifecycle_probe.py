#!/usr/bin/env python3
"""Probe the SDK's exact first lifecycle on macOS without setting interface state."""

import ctypes
from pathlib import Path
import sys
import time


LIBUSB = Path("/opt/homebrew/lib/libusb-1.0.dylib")
VENDOR = 0x0E36
PRODUCT = 0x001B


def check(result, operation):
    if result < 0:
        raise RuntimeError(f"{operation}: libusb status {result}")
    return result


def main():
    libusb = ctypes.CDLL(str(LIBUSB))
    context = ctypes.c_void_p()
    handle = ctypes.c_void_p()

    libusb.libusb_init.argtypes = [ctypes.POINTER(ctypes.c_void_p)]
    libusb.libusb_open_device_with_vid_pid.argtypes = [
        ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint16
    ]
    libusb.libusb_open_device_with_vid_pid.restype = ctypes.c_void_p
    libusb.libusb_claim_interface.argtypes = [ctypes.c_void_p, ctypes.c_int]
    libusb.libusb_set_interface_alt_setting.argtypes = [
        ctypes.c_void_p, ctypes.c_int, ctypes.c_int
    ]
    libusb.libusb_release_interface.argtypes = [ctypes.c_void_p, ctypes.c_int]
    libusb.libusb_close.argtypes = [ctypes.c_void_p]
    libusb.libusb_exit.argtypes = [ctypes.c_void_p]
    libusb.libusb_control_transfer.argtypes = [
        ctypes.c_void_p, ctypes.c_uint8, ctypes.c_uint8,
        ctypes.c_uint16, ctypes.c_uint16, ctypes.POINTER(ctypes.c_ubyte),
        ctypes.c_uint16, ctypes.c_uint,
    ]
    libusb.libusb_bulk_transfer.argtypes = [
        ctypes.c_void_p, ctypes.c_ubyte, ctypes.POINTER(ctypes.c_ubyte),
        ctypes.c_int, ctypes.POINTER(ctypes.c_int), ctypes.c_uint,
    ]
    check(libusb.libusb_init(ctypes.byref(context)), "init")
    try:
        handle = libusb.libusb_open_device_with_vid_pid(
            context, VENDOR, PRODUCT
        )
        if not handle:
            raise RuntimeError("HS5 0e36:001b not found")
        check(libusb.libusb_claim_interface(handle, 0), "claim")
        check(libusb.libusb_set_interface_alt_setting(
            handle, 0, 1
        ), "select alternate setting 1 for pipe creation")
        check(libusb.libusb_control_transfer(
            handle, 0x01, 0x0B, 0, 0, None, 0, 1000
        ), "restore alternate setting 0 without rebuilding pipes")
        for value in (1, 0):
            data = (ctypes.c_ubyte * 1)(value)
            check(libusb.libusb_control_transfer(
                handle, 0x40, 0xA0, 0xE600, 0, data, 1, 1000
            ), f"control reset {value}")
        time.sleep(0.05)
        output = (ctypes.c_ubyte * 1)(0)
        transferred = ctypes.c_int()
        check(libusb.libusb_bulk_transfer(
            handle, 0x01, output, 1, ctypes.byref(transferred), 1000
        ), "bulk OUT 0x01")
        if transferred.value != 1:
            raise RuntimeError(f"bulk OUT transferred {transferred.value}")
        response = (ctypes.c_ubyte * 11)()
        check(libusb.libusb_bulk_transfer(
            handle, 0x81, response, 11, ctypes.byref(transferred), 1000
        ), "bulk IN 0x81")
        if transferred.value != 11:
            raise RuntimeError(f"bulk IN transferred {transferred.value}")
        print("Exact SDK lifecycle succeeded: control reset, OUT 1, IN 11")
        return 0
    except RuntimeError as exc:
        print(f"exact lifecycle failed: {exc}", file=sys.stderr)
        return 1
    finally:
        if handle:
            libusb.libusb_release_interface(handle, 0)
            libusb.libusb_close(handle)
        if context:
            libusb.libusb_exit(context)


if __name__ == "__main__":
    sys.exit(main())
