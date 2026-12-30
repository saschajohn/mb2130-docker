VERSION   = 1.0
CC       ?= cc
CFLAGS   ?= -O2 -g
CUPSCONF ?= cups-config
CFLAGS   += -std=gnu99 -Wall -Wextra -Wno-deprecated-declarations -DVERSION='"$(VERSION)"'
BUILD    ?= build
SERVERBIN = $(shell $(CUPSCONF) --serverbin)
DATADIR   = $(shell $(CUPSCONF) --datadir)
# Panasonic's halftone table, from the original driver package. Optional but recommended.
TABLE    ?=

all: $(BUILD)/rastertomb2100 $(BUILD)/mb2100.ppd

$(BUILD)/rastertomb2100: src/rastertomb2100.c src/gdi.c src/strip.c src/gdi.h src/strip.h src/qmtab.h
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(shell $(CUPSCONF) --cflags) $(CPPFLAGS) -o $@ src/rastertomb2100.c src/gdi.c src/strip.c $(LDFLAGS) $(shell $(CUPSCONF) --image --libs) -lm

$(BUILD)/mb2100.ppd: ppd/make-ppd.py src/gdi.c
	mkdir -p $(BUILD)
	python3 ppd/make-ppd.py src/gdi.c > $@.tmp && mv $@.tmp $@

$(BUILD)/ppm2gdi: tests/ppm2gdi.c src/gdi.c src/strip.c src/gdi.h src/strip.h src/qmtab.h
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ tests/ppm2gdi.c src/gdi.c src/strip.c -lm

$(BUILD)/decode: tests/decode.c
	mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -o $@ tests/decode.c -ljbig

install: all
	install -d $(DESTDIR)$(SERVERBIN)/filter $(DESTDIR)$(DATADIR)/mb2100 $(DESTDIR)/usr/share/ppd/panasonic
	install -m 755 $(BUILD)/rastertomb2100 $(DESTDIR)$(SERVERBIN)/filter/
	install -m 644 $(BUILD)/mb2100.ppd $(DESTDIR)/usr/share/ppd/panasonic/
	@if [ -n "$(TABLE)" ]; then install -m 644 "$(TABLE)" $(DESTDIR)$(DATADIR)/mb2100/halftone.tbl; \
	else echo "note: no TABLE= given, the built-in halftone screen will be used"; fi

uninstall:
	rm -f $(DESTDIR)$(SERVERBIN)/filter/rastertomb2100 $(DESTDIR)$(DATADIR)/mb2100/halftone.tbl $(DESTDIR)/usr/share/ppd/panasonic/mb2100.ppd

clean:
	rm -rf $(BUILD)

.PHONY: all install uninstall clean
