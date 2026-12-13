CC ?= cc
PKG_CONFIG ?= pkg-config
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic
CPPFLAGS += $(shell $(PKG_CONFIG) --cflags libusb-1.0)
LDLIBS += $(shell $(PKG_CONFIG) --libs libusb-1.0)

.PHONY: all clean

all: hs5-usb-probe hs5-fx2-load hs5-usb-replay hs5-iousb-replay

hs5-usb-probe: hs5_usb_probe.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

hs5-fx2-load: hs5_fx2_load.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

hs5-usb-replay: hs5_usb_replay.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

hs5-iousb-replay: hs5_iousb_replay.m
	$(CC) -fobjc-arc -std=c11 -Wall -Wextra -Wpedantic $< \
		-framework Foundation -framework IOKit -framework IOUSBHost -o $@

clean:
	rm -f hs5-usb-probe hs5-fx2-load hs5-usb-replay hs5-iousb-replay
