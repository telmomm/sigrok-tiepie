CC ?= cc
TIEPIE_PREFIX ?= /usr
TIEPIE_INCLUDE_DIR ?= $(TIEPIE_PREFIX)/include
TIEPIE_LIB_DIR ?= $(TIEPIE_PREFIX)/lib
CFLAGS ?= -O2
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic
CPPFLAGS += -I$(TIEPIE_INCLUDE_DIR)
LDFLAGS += -L$(TIEPIE_LIB_DIR)
LDLIBS += -ltiepie-hw

.PHONY: all clean

all: hs5-sdk-probe hs5-sdk-block hs5-sdk-experiment hs5-sdk-sweep

hs5-sdk-probe: hs5_sdk_probe.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

hs5-sdk-block: hs5_sdk_block.c hs5_marker.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

hs5-sdk-experiment: hs5_sdk_experiment.c hs5_marker.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

hs5-sdk-sweep: hs5_sdk_sweep.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $< $(LDFLAGS) $(LDLIBS) -lm -o $@

clean:
	rm -f hs5-sdk-probe hs5-sdk-block hs5-sdk-experiment hs5-sdk-sweep
