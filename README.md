# 4ft3rd4rk

**[KDE Plasma](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk-kde.tar.gz) · [GNOME](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk-gnome.zip) · [Source (XScreenSaver, sway, Hyprland)](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk.tar.gz) · [All releases](https://github.com/CyberspaceVii/4ft3rd4rk/releases)**

Winged toasters drift across the dark toward a crimson clawfoot tub, get
pulled in, spiral down past the rubber duck and go out in a blue electric zap.
More keep coming. A screensaver for Linux desktops, in the spirit of the
late-night screensavers of the 1990s.

![4ft3rd4rk](assets/screenshot.png)

## Running it directly

Once the program is installed (see [XScreenSaver](#xscreensaver-x11) for the build steps), you can
run it on its own:

```sh
4ft3rd4rk                        # fullscreen
4ft3rd4rk --window --count 12    # in a window, with 12 toasters
```

| Option | Default | |
| --- | --- | --- |
| `--count N` | 7 | Number of toasters, 1 to 50 |
| `--speed N` | 1 | Animation speed, 0.1 to 3 |
| `--window` | | Open in a resizable window |
| `--seed N` | random | Repeat the same flight paths |

`4ft3rd4rk --help` lists the rest.

## Which download?

Wayland desktops have no common screensaver system, so there is a separate
version for each desktop, installed the way that desktop normally installs
add-ons.

| Desktop | Download | What you get |
| --- | --- | --- |
| KDE Plasma 6 | [4ft3rd4rk-kde.tar.gz](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk-kde.tar.gz) | A wallpaper plugin for the lock screen or the desktop. |
| GNOME 45 to 51 | [4ft3rd4rk-gnome.zip](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk-gnome.zip) | An extension that starts after a few idle minutes. |
| Any X11 desktop with XScreenSaver | [4ft3rd4rk.tar.gz](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk.tar.gz) | A screensaver you select in `xscreensaver-settings`. |
| sway, Hyprland and other compositors | [4ft3rd4rk.tar.gz](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk.tar.gz) | A fullscreen program you start from your idle daemon. |

4ft3rd4rk never locks your session or handles your password. Locking stays
with your desktop.

## KDE Plasma 6

1. Download [4ft3rd4rk-kde.tar.gz](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk-kde.tar.gz).
2. Install it for your user:

   ```sh
   kpackagetool6 -t Plasma/Wallpaper -i 4ft3rd4rk-kde.tar.gz
   ```

3. Choose where it plays:
   - **Lock screen:** System Settings → Screen Locking → Appearance, and set
     the wallpaper type to **4ft3rd4rk**. The "Lock screen automatically"
     delay becomes your screensaver timeout.
   - **Desktop:** right-click the desktop → Desktop and Wallpaper, and set the
     wallpaper type to **4ft3rd4rk**.

Both let you set the number of toasters and the speed. Plasma can't show a
screensaver without locking, so on KDE the lock screen is where it runs.

To update, run the same command with `-u` instead of `-i`. To uninstall:

```sh
kpackagetool6 -t Plasma/Wallpaper -r org.cyberspace7.4ft3rd4rk
```

## GNOME

1. Download [4ft3rd4rk-gnome.zip](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk-gnome.zip).
2. Install it:

   ```sh
   gnome-extensions install 4ft3rd4rk-gnome.zip
   ```

3. Log out and back in. GNOME on Wayland only picks up new extensions at login.
4. Enable it, then open its settings:

   ```sh
   gnome-extensions enable 4ft3rd4rk@cyberspace7.org
   gnome-extensions prefs 4ft3rd4rk@cyberspace7.org
   ```

It starts after 3 idle minutes by default and waits while a video or
presentation is keeping the screen awake. Any key, click or mouse movement
dismisses it. The settings window has the delay, number of toasters, speed
and a Preview button.

GNOME still turns the screen off on its own schedule. Set **Settings → Power →
Screen Blank** longer than the extension's delay, or you will only see it for
a moment. When the screen locks, the normal GNOME lock screen takes over.

To update, install the new zip with `gnome-extensions install --force` and log
out and back in. To uninstall:

```sh
gnome-extensions uninstall 4ft3rd4rk@cyberspace7.org
```

## XScreenSaver (X11)

Download [4ft3rd4rk.tar.gz](https://github.com/CyberspaceVii/4ft3rd4rk/releases/latest/download/4ft3rd4rk.tar.gz)
and install the build requirements:

| Distribution | Packages |
| --- | --- |
| Arch | `base-devel cairo libx11 python` |
| Debian, Ubuntu | `build-essential pkg-config libcairo2-dev libx11-dev python3` |
| Fedora | `gcc make pkgconf cairo-devel libX11-devel python3` |

Build and install:

```sh
tar xzf 4ft3rd4rk.tar.gz
cd 4ft3rd4rk
make
sudo make install-xscreensaver
```

This puts the program in `/usr/local/bin` and its settings page in
XScreenSaver's config folder. XScreenSaver only lists screensavers named in
`~/.xscreensaver`, so open `xscreensaver-settings` once to create that file,
close it, and add this line inside the `programs:` list:

```
  4ft3rd4rk --root \n\
```

Open `xscreensaver-settings` again and pick **4ft3rd4rk**.

To uninstall, run `sudo make uninstall-xscreensaver` from the same folder.

## sway, Hyprland and other compositors

Build and install the program as above, but use `sudo make install` instead.
It runs through XWayland, so make sure XWayland is enabled. Then start it from
your idle daemon.

sway (`~/.config/sway/config`):

```
exec swayidle -w timeout 300 '4ft3rd4rk' timeout 600 'swaylock -f'
```

Hyprland (`~/.config/hypr/hypridle.conf`):

```ini
listener {
    timeout = 300
    on-timeout = 4ft3rd4rk
}
```

Move the mouse or press a key to exit. To uninstall, run `sudo make uninstall`.

## License

[WTFPL](LICENSE). Code and artwork by cyberspace7.

4ft3rd4rk is a homage to the After Dark screensavers of the 1990s. It is not
affiliated with or endorsed by their owners and contains none of their code
or artwork.

[cyberspace7.org](https://cyberspace7.org)
