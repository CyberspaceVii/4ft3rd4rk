VERSION     := 1.0.0
UUID        := 4ft3rd4rk@cyberspace7.org
KDE_ID      := org.cyberspace7.4ft3rd4rk

CC          ?= cc
PKG_CONFIG  ?= pkg-config
PYTHON      ?= python3
CFLAGS      ?= -O2 -g
CPPFLAGS    += $(shell $(PKG_CONFIG) --cflags cairo-xlib x11) -Ibuild -DVERSION='"$(VERSION)"'
CFLAGS      += -std=c11 -Wall -Wextra -Wpedantic
LDLIBS      += $(shell $(PKG_CONFIG) --libs cairo-xlib x11) -lm

PREFIX      ?= /usr/local
BINDIR      ?= $(PREFIX)/bin
# XScreenSaver only reads hack configs from its own compiled-in directory.
XSS_CONFDIR ?= /usr/share/xscreensaver/config

IMAGES      := assets/buddy.png assets/tub-back.png assets/tub-front.png
KDE_BUILD   := build/kde
GNOME_BUILD := build/gnome
GNOME_ZIP   := build/$(UUID).shell-extension.zip
SOURCES     := Makefile README.md LICENSE src core kde gnome xscreensaver $(IMAGES) assets/screenshot.png

.PHONY: all program kde gnome dist clean install uninstall \
        install-xscreensaver uninstall-xscreensaver \
        install-kde uninstall-kde install-gnome uninstall-gnome

all: program
program: build/4ft3rd4rk

build/assets.h: src/embed-assets.py $(IMAGES)
	mkdir -p build
	$(PYTHON) src/embed-assets.py $@

build/4ft3rd4rk: src/4ft3rd4rk.c build/assets.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $< $(LDLIBS)

kde: $(KDE_BUILD)/metadata.json
$(KDE_BUILD)/metadata.json: kde/metadata.json.in kde/contents/ui/*.qml kde/contents/config/main.xml core/swarm.mjs $(IMAGES)
	rm -rf $(KDE_BUILD)
	mkdir -p $(KDE_BUILD)/contents/ui $(KDE_BUILD)/contents/config $(KDE_BUILD)/contents/images
	cp kde/contents/ui/*.qml core/swarm.mjs $(KDE_BUILD)/contents/ui/
	cp kde/contents/config/main.xml $(KDE_BUILD)/contents/config/
	cp $(IMAGES) $(KDE_BUILD)/contents/images/
	sed 's/@VERSION@/$(VERSION)/' kde/metadata.json.in > $@

gnome: $(GNOME_ZIP)
$(GNOME_ZIP): gnome/metadata.json.in gnome/*.js gnome/schemas/*.gschema.xml core/swarm.mjs $(IMAGES)
	rm -rf $(GNOME_BUILD) $@
	mkdir -p $(GNOME_BUILD)/images $(GNOME_BUILD)/schemas
	cp gnome/extension.js gnome/prefs.js $(GNOME_BUILD)/
	cp core/swarm.mjs $(GNOME_BUILD)/swarm.js
	cp $(IMAGES) $(GNOME_BUILD)/images/
	cp gnome/schemas/*.gschema.xml $(GNOME_BUILD)/schemas/
	glib-compile-schemas --strict $(GNOME_BUILD)/schemas
	sed 's/@VERSION@/$(VERSION)/' gnome/metadata.json.in > $(GNOME_BUILD)/metadata.json
	cd $(GNOME_BUILD) && zip -qrX ../$(notdir $@) .

dist: kde gnome
	rm -rf dist && mkdir -p dist
	tar --transform 's,^,4ft3rd4rk/,' --owner=0 --group=0 --numeric-owner \
	    -czf dist/4ft3rd4rk.tar.gz $(SOURCES)
	tar -C $(KDE_BUILD) --owner=0 --group=0 --numeric-owner \
	    -czf dist/4ft3rd4rk-kde.tar.gz metadata.json contents
	cp $(GNOME_ZIP) dist/4ft3rd4rk-gnome.zip
	cd dist && sha256sum * > SHA256SUMS

install: program
	install -Dm755 build/4ft3rd4rk $(DESTDIR)$(BINDIR)/4ft3rd4rk

uninstall:
	rm -f $(DESTDIR)$(BINDIR)/4ft3rd4rk

install-xscreensaver: install
	install -Dm644 xscreensaver/4ft3rd4rk.xml $(DESTDIR)$(XSS_CONFDIR)/4ft3rd4rk.xml

uninstall-xscreensaver: uninstall
	rm -f $(DESTDIR)$(XSS_CONFDIR)/4ft3rd4rk.xml

install-kde: kde
	kpackagetool6 -t Plasma/Wallpaper -u $(KDE_BUILD) 2>/dev/null || \
	kpackagetool6 -t Plasma/Wallpaper -i $(KDE_BUILD)

uninstall-kde:
	kpackagetool6 -t Plasma/Wallpaper -r $(KDE_ID)

install-gnome: gnome
	gnome-extensions install --force $(GNOME_ZIP)

uninstall-gnome:
	gnome-extensions uninstall $(UUID)

clean:
	rm -rf build dist
