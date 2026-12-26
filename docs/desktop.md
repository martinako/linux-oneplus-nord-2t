# Desktop

Fedora 45 with GNOME 51 on Wayland. The project started with Debian 13 and XFCE on X11; GNOME turned out better for touch, and Debian stayed as the base and rescue system.

## What is changed

| Change | Where |
|---|---|
| Landscape by default, scale 1.25 | `/etc/xdg/monitors.xml` |
| Rotate button | `nord2t-rotate` |
| Bigger on-screen keyboard that opens with any text field | `nord2t-keyboard@nord2t` extension |
| Press and hold: right click or drag. Bigger icons, and pages that also turn up and down | `nord2t-touch@nord2t` extension |
| Bottom dock, big icons in Files | `/etc/dconf/db/local.d/50-nord2t` |

These are defaults: anything can be changed in Settings.

**Press and hold** (0.4 s) on a window and a circle appears. Lift the finger for a right click, or move it to drag tabs, files or text; the drag happens when you lift.

GNOME loads extensions at login: log out after changing one.

## Problems and solutions

- **Everything tiny.** The panel does not report its size. At scale 2 in landscape only 540 points of height are left, and some windows do not fit.
- **Dragging live is not possible.** While a finger touches the screen, GNOME takes the pointer away from the window.
- **The gesture stopped working after a while.** It counted fingers, and when GNOME takes over a touch, `TOUCH_END` never arrives. It no longer counts.
- **The keyboard covered the password on the lock screen**, and tapping the field hid it. It is smaller there, and a tap never hides it.
- **Icons cut off** with a different grid: GNOME does not lay them out again when the number of rows changes.
- **Some applications draw their own title bar** and only listen to the mouse there. The extension has a list of them (`OWN_TITLEBAR`).
- X11 applications do not open the keyboard by themselves. If one also supports Wayland, start it without `DISPLAY`.

## How to check

```sh
gnome-extensions list --enabled
journalctl --user -b | grep nord2t-touch
```

## What is left

- Automatic rotation: the sensor depends on an auxiliary processor (SCP) that needs its own firmware.
- Both extensions only declare support for GNOME 51.
