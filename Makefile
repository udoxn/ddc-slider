GETTEXT_PACKAGE = xfce4-ddc-slider
PREFIX ?= /usr
LOCALEDIR = $(PREFIX)/share/locale

PKGS    = libxfce4panel-2.0 gtk+-3.0
CFLAGS ?= -O2 -Wall
CFLAGS += -fPIC $(shell pkg-config --cflags $(PKGS)) \
          -DGETTEXT_PACKAGE='"$(GETTEXT_PACKAGE)"' -DLOCALEDIR='"$(LOCALEDIR)"'
LDLIBS  = $(shell pkg-config --libs $(PKGS))

PLUGIN_LIBDIR = $(shell pkg-config --variable=libdir libxfce4panel-2.0)/xfce4/panel/plugins
PLUGIN_DATADIR = $(PREFIX)/share/xfce4/panel/plugins

LINGUAS = $(basename $(notdir $(wildcard po/*.po)))
MOFILES = $(addprefix po/,$(addsuffix .mo,$(LINGUAS)))

all: libddc-slider.so $(MOFILES)

libddc-slider.so: ddc-slider.c
	$(CC) $(CFLAGS) -shared -o $@ $< $(LDFLAGS) $(LDLIBS)

po/%.mo: po/%.po
	msgfmt -c -o $@ $<

# Regenerate the template and merge it into existing translations
update-po:
	xgettext --from-code=UTF-8 --keyword=_ --keyword=N_ --add-comments=TRANSLATORS \
	         --package-name=$(GETTEXT_PACKAGE) -o po/$(GETTEXT_PACKAGE).pot ddc-slider.c
	for po in po/*.po; do msgmerge --update --backup=none $$po po/$(GETTEXT_PACKAGE).pot; done

install: all
	install -Dm644 libddc-slider.so $(DESTDIR)$(PLUGIN_LIBDIR)/libddc-slider.so
	install -Dm644 ddc-slider.desktop $(DESTDIR)$(PLUGIN_DATADIR)/ddc-slider.desktop
	for l in $(LINGUAS); do \
	    install -Dm644 po/$$l.mo $(DESTDIR)$(LOCALEDIR)/$$l/LC_MESSAGES/$(GETTEXT_PACKAGE).mo; \
	done

uninstall:
	rm -f $(DESTDIR)$(PLUGIN_LIBDIR)/libddc-slider.so $(DESTDIR)$(PLUGIN_DATADIR)/ddc-slider.desktop
	for l in $(LINGUAS); do \
	    rm -f $(DESTDIR)$(LOCALEDIR)/$$l/LC_MESSAGES/$(GETTEXT_PACKAGE).mo; \
	done

clean:
	rm -f libddc-slider.so po/*.mo

.PHONY: all update-po install uninstall clean
