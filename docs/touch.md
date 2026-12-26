# Touch

Focaltech FT3518 on I²C at `0x38`, interrupt on GPIO 21, reset on GPIO 20, 3.0 V from the MT6360 `ldo2`. Mainline driver (`edt-ft5x06`).

## How it works

The board only changes the interrupt to a **falling edge**, as in the stock device tree overlay (entry 7, `project_id` `0x5579` = 21881).

GNOME rotates touch input together with the picture, because `simpledrm` reports the screen as a built-in DSI connector (patch 0004).

## Problems and solutions

- **Touch did not follow the rotation in GNOME.** A touchscreen without a match goes to the built-in monitor, and a connector of type `Unknown` does not count as one. Mapping it by hand through `gsettings` cannot work: the panel has no EDID, so there is no vendor to match.

## How to check

```sh
sudo dnf install evtest
sudo evtest    # choose the ft5x06 device
```

All of the panel answers: x 17-1070 of 0-1079 and y 46-2399 of 0-2399 with a finger, without read errors.

## What is left

- Waking the phone with a double tap. While the screen is off, `nord2t-screen` discards touch.
