# ddc-slider

English | [日本語](README.ja.md)

A minimal Xfce panel plugin that adjusts monitor brightness over DDC/CI.
It uses `ddcutil` to read and write the brightness.

## Features

- Click the panel icon to show the display name and a horizontal brightness slider
- Scroll the mouse wheel over the icon or the slider to change brightness in steps of 5 (up = brighter)
- Controls the first DDC/CI capable monitor detected
- User interface in English and Japanese (follows your locale)

## Requirements

- `ddcutil` (set it up so that a regular user can run `ddcutil detect`, e.g. by joining the `i2c` group)
- For building: `gcc`, `make`, `pkg-config`, `gettext` (`msgfmt`), and the development packages for `libxfce4panel-2.0` and `gtk+-3.0`
  (on Debian-based systems: `libxfce4panel-2.0-dev`, `libgtk-3-dev`, `gettext`)

## Build and install

```sh
make
sudo make install
xfce4-panel -r
```

Then add "DDC Brightness Slider" from the panel's "Add New Items" dialog.

Uninstall:

```sh
sudo make uninstall
```

## Translations

Translations live in `po/` as gettext `.po` files. After changing user-visible
strings in `ddc-slider.c`, regenerate the template and merge it into the
existing translations:

```sh
make update-po
```

To add a new language, copy `po/xfce4-ddc-slider.pot` to `po/<lang>.po`, fill in
the translations, and add `Name[<lang>]` / `Comment[<lang>]` to `ddc-slider.desktop`.
