# Builds the native C macOS-style Cmd+Tab switcher.
#   macos-window-switcher     tiny dispatcher (no GTK), installed to ~/.local/bin
#   macos-window-switcher-ui  GTK4 + gtk4-layer-shell overlay, installed to ~/.local/share/macos-window-switcher
CC      ?= gcc
CFLAGS  ?= -O2 -Wall
PREFIX  ?= $(HOME)/.local
BINDIR  ?= $(PREFIX)/bin
UIDIR   ?= $(PREFIX)/share/macos-window-switcher

# Arch names the pkg-config file gtk4-layer-shell; Debian/Ubuntu name it gtk4-layer-shell-0.
LS_PC := $(shell pkg-config --exists gtk4-layer-shell && echo gtk4-layer-shell || echo gtk4-layer-shell-0)
UI_CFLAGS := $(shell pkg-config --cflags gtk4 $(LS_PC))
UI_LIBS   := $(shell pkg-config --libs gtk4 $(LS_PC))

.PHONY: all clean install check-deps

all: macos-window-switcher macos-window-switcher-ui

check-deps:
	@command -v $(CC) >/dev/null || { echo "missing C compiler ($(CC))"; exit 1; }
	@pkg-config --exists gtk4 || { echo "missing gtk4 development files"; exit 1; }
	@pkg-config --exists $(LS_PC) || { echo "missing gtk4-layer-shell development files"; exit 1; }

macos-window-switcher: launcher.c
	$(CC) $(CFLAGS) -o $@ $<

macos-window-switcher-ui: switcher.c
	$(CC) $(CFLAGS) -o $@ $< $(UI_CFLAGS) $(UI_LIBS) -lm

install: all
	install -Dm755 macos-window-switcher $(DESTDIR)$(BINDIR)/macos-window-switcher
	install -Dm755 macos-window-switcher-ui $(DESTDIR)$(UIDIR)/macos-window-switcher-ui

clean:
	rm -f macos-window-switcher macos-window-switcher-ui
