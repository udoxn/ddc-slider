PKGS    = libxfce4panel-2.0 gtk+-3.0
CFLAGS ?= -O2 -Wall
CFLAGS += -fPIC $(shell pkg-config --cflags $(PKGS))
LDLIBS  = $(shell pkg-config --libs $(PKGS))

PLUGIN_LIBDIR = $(shell pkg-config --variable=libdir libxfce4panel-2.0)/xfce4/panel/plugins
PLUGIN_DATADIR = /usr/share/xfce4/panel/plugins

libddc-slider.so: ddc-slider.c
	$(CC) $(CFLAGS) -shared -o $@ $< $(LDFLAGS) $(LDLIBS)

install: libddc-slider.so
	install -Dm644 libddc-slider.so $(DESTDIR)$(PLUGIN_LIBDIR)/libddc-slider.so
	install -Dm644 ddc-slider.desktop $(DESTDIR)$(PLUGIN_DATADIR)/ddc-slider.desktop

uninstall:
	rm -f $(DESTDIR)$(PLUGIN_LIBDIR)/libddc-slider.so $(DESTDIR)$(PLUGIN_DATADIR)/ddc-slider.desktop

clean:
	rm -f libddc-slider.so

.PHONY: install uninstall clean
