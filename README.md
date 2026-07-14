# touch-longpress-rightclick

Small X11 helper for direct touchscreens. It listens for XInput2 touch events,
sends a left click for a normal tap, and sends a right click when a finger is
held still for a configured time.

It is intended for X.Org desktop sessions where a touchscreen is treated as a
plain direct touch device and the desktop does not provide Windows-like touch
behavior. The helper does not modify kernel, libinput, or X.Org drivers.

Practical test case: Xfce/X.Org with an ILITEK `222a:0001` touchscreen
reported by XInput as `ILITEK ILITEK-TP`. In that setup, mapping the touch
device to the real monitor output was required for reliable double-clicking.

## Guided installation

For the tested ILITEK panel on `HDMI-2`:

```sh
./install-touch-longpress-rightclick.sh \
  --device "ILITEK ILITEK-TP" \
  --output HDMI-2
```

The installer builds the helper, installs it to `/usr/local/bin`, writes a
small config file under `~/.config/touch-longpress-rightclick/`, and creates
an XDG autostart entry for the current user.

Useful modes:

```sh
./install-touch-longpress-rightclick.sh --no-deps
./install-touch-longpress-rightclick.sh --no-autostart
./install-touch-longpress-rightclick.sh --uninstall
```

The autostart wrapper also sets practical Xfce values:

```text
Thunar single-click: off
Desktop icon single-click: off
Double-click time: 650 ms
Double-click distance: 32 px
```

Build:

```sh
make
```

Run for the ILITEK panel:

```sh
./touch-longpress-rightclick -n "ILITEK ILITEK-TP" -t 560 -m 32 -v
```

Options:

- `-n`: touchscreen device name from `xinput list --name-only`
- `-t`: long-press time in milliseconds, default `560`
- `-m`: movement tolerance in root-window pixels, default `32`
- `-b`: generated button, default `3`
- `-l`: generated normal-tap button, default `1`
- `-v`: diagnostic output

If the touchscreen belongs only to one monitor in a multi-monitor desktop, map
it to that output:

```sh
xinput map-to-output "ILITEK ILITEK-TP" HDMI-2
```

The helper does not grab or disable the touchscreen.
