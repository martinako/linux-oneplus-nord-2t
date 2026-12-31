# Flashlight

The rear flash is driven by the MT6360 PMIC's two FLED current sources. The Nord 2T has two white LEDs next to each other, one per channel. Linux exposes them through the mainline `leds-mt6360` driver as LED class devices and as V4L2 flash subdevices.

## How it works

`kernel/patches/0022-flashlight.patch` adds a `mediatek,mt6360-led` controller under the MT6360 PMIC with both flash channels (`led@4` and `led@5`). `kernel/config` enables `CONFIG_NEW_LEDS`, `LEDS_CLASS`, `LEDS_CLASS_FLASH`, `LEDS_CLASS_MULTICOLOR`, `LEDS_MT6360=y` and `CONFIG_V4L2_FLASH_LED_CLASS=y`.

`leds-mt6360` registers each flash LED with `v4l2_flash_init()`, but that only queues it on the V4L2 async list; nothing binds it. The same `0022-flashlight.patch` detaches the flash subdevs from the async list and registers them on a per-controller V4L2 device, creating `/dev/v4l-subdevN` nodes. The LED class devices remain available.

The two LED class devices are `white:flash-1` (FLED1) and `white:flash-2` (FLED2). Both are off at boot. The V4L2 subdev minor numbers depend on probe order; match them by `/sys/class/video4linux/v4l-subdev*/name` (`white:flash-1` / `white:flash-2`).

| Setting | Limit |
|---|---|
| Torch | 25-150 mA per channel (`brightness` 1-11, 12.5 mA steps; V4L2 `intensity_torch_mode` 25000-150000) |
| Strobe | 750 mA (FLED1) / 800 mA (FLED2); V4L2 `intensity_flash_mode` 50000-750000/800000 |
| Strobe timeout | 1024000 us; V4L2 `strobe_timeout` 64000-1024000 in 32000 us steps; one shared hardware timeout register |

The stock 21881 device tree has 37.5 mA torch defaults and 750/800 mA strobe currents; the vendor driver drives both channels together. The Linux DT keeps the vendor strobe values and caps torch at 150 mA per channel, below the PMIC's 400 mA per-channel maximum. Both channels can be driven independently.

## How to check

LED class:

```sh
ls /sys/class/leds/                 # white:flash-1, white:flash-2

# Torch: brightness 1..11 = 25..150 mA per channel
echo 8 | sudo tee /sys/class/leds/white:flash-1/brightness
echo 8 | sudo tee /sys/class/leds/white:flash-2/brightness

# Off
echo 0 | sudo tee /sys/class/leds/white:flash-1/brightness
echo 0 | sudo tee /sys/class/leds/white:flash-2/brightness
```

For a one-off strobe, set the timeout and current before firing:

```sh
# 512 ms timeout (shared by both channels), 250 mA
echo 512000 | sudo tee /sys/class/leds/white:flash-1/flash_timeout
echo 250000 | sudo tee /sys/class/leds/white:flash-1/flash_brightness
echo 1 | sudo tee /sys/class/leds/white:flash-1/flash_strobe
echo 0 | sudo tee /sys/class/leds/white:flash-1/flash_strobe
```

`flash_fault` is empty when there is no fault. Both channels are mutually exclusive between torch and strobe in the driver: turning on torch while a strobe is active returns `-EBUSY`, and vice versa.

V4L2 flash:

```sh
# Find the subdev for each channel
for f in /sys/class/video4linux/v4l-subdev*/name; do echo "$f: $(cat "$f")"; done

# On image #38: /dev/v4l-subdev0 = white:flash-1, /dev/v4l-subdev1 = white:flash-2
v4l2-ctl -d /dev/v4l-subdev0 --list-ctrls

# Torch at 62.5 mA, then off
sudo v4l2-ctl -d /dev/v4l-subdev0 --set-ctrl=led_mode=2,intensity_torch_mode=62500
sudo v4l2-ctl -d /dev/v4l-subdev0 --set-ctrl=led_mode=0

# Software strobe, 250 mA, 512 ms; query in the same open
sudo v4l2-ctl -d /dev/v4l-subdev1 \
  --set-ctrl=strobe_timeout=512000,intensity_flash_mode=250000,led_mode=1,strobe=1 \
  --get-ctrl=strobe_status,faults
sudo v4l2-ctl -d /dev/v4l-subdev1 --set-ctrl=stop_strobe=1,led_mode=0
```

The subdev exposes `led_mode` (0 Off, 1 Flash, 2 Torch), `strobe_source`, `strobe`, `stop_strobe`, `strobe_status`, `strobe_timeout`, `intensity_flash_mode`, `intensity_torch_mode` and `faults`.

## Helper and desktop launcher

`device/rootfs/usr/local/bin/nord2t-flashlight` is a POSIX `sh` wrapper for both channels:

```sh
nord2t-flashlight status          # white:flash-1: 0/11, white:flash-2: 0/11
nord2t-flashlight on              # both on, default level 8 (112.5 mA per channel)
nord2t-flashlight on 4            # explicit level 1..11
nord2t-flashlight off
nord2t-flashlight toggle          # default action when called with no argument
```

It uses only the LED class sysfs files and has no distro-specific dependencies. `device/rootfs/etc/udev/rules.d/61-nord2t-flashlight.rules` grants the `video` group read/write access to `white:flash-*/brightness`; the installer puts the desktop user in `video`. `device/rootfs/usr/share/applications/nord2t-flashlight.desktop` provides a generic “Flashlight” launcher that runs `nord2t-flashlight toggle`.

On an existing system, install those files and reload udev:

```sh
sudo udevadm control --reload-rules
sudo udevadm trigger --subsystem-match=leds --action=change
```

No kernel rebuild or reboot is needed.

## Problems and solutions

- **No LED class devices.** `CONFIG_NEW_LEDS` was unset, so `leds-mt6360` was not built even though the MT6360 MFD driver already registered the `mt6360-led` cell. Enable the LED/flash class options and add the DT controller.
- **No `/dev/v4l-subdev` node with `CONFIG_V4L2_FLASH_LED_CLASS` alone.** `v4l2_flash_init()` queues the subdev on the async list, and no camera notifier matches the MT6360 LED children. `0022-flashlight.patch` registers the flash subdevs on a standalone V4L2 device instead.
- **LED sysfs writes return `-EBUSY` while a V4L2 flash subdev is open.** `v4l2_flash_open()` disables the LED sysfs interface for that channel and `v4l2_flash_close()` re-enables it. Keep V4L2 tools short-lived; sysfs works again after close.
- **Strobe can look finicky.** The upstream driver only writes the hardware timeout register (`STRBTO`) when userspace writes `flash_timeout` (or when V4L2 control setup runs at probe, which now programs the DT default). The register is shared by both channels. Repeated writes of the same strobe state only log `No change in strobe state`. Mixing torch and strobe logs `Please disable strobe first` / `Setting an LED's brightness failed (-16)`.
- **Read `strobe_status` in the same open as the strobe.** `leds-mt6360` advertises an external strobe; `v4l2_flash_open()` resynchronises controls and calls `external_strobe_set(false)` for software strobe mode, which clears the strobe state. Use one `v4l2-ctl` invocation for set+get, or keep the subdev open.

## Verified

On 2026-12-30, image `937dbf68…` (#38) booted cleanly and both LEDs were verified on the phone:

- `white:flash-1` and `white:flash-2` both light their LED and dim across brightness 0-11.
- Turning both on is visibly brighter than either alone.
- The two LEDs look identical white; no warm/cold difference was noticed.
- Strobe works after setting `flash_timeout`; no flash fault was reported.
- V4L2 subdevs `/dev/v4l-subdev0` (`white:flash-1`) and `/dev/v4l-subdev1` (`white:flash-2`) expose all flash controls; V4L2 torch at 62.5 mA works and `led_mode=0` turns it off.
- While a subdev fd is held open, LED sysfs writes fail with `-EBUSY`; after close they work again.
- V4L2 software strobe reports `strobe_status: 1` and `faults: 0x00000000` within the open.
- Both channels are left at brightness 0 / strobe 0 after testing; no `mt6360-led` probe or V4L2 registration errors in `dmesg`.
- `nord2t-flashlight` was verified as the desktop user on the phone: `on 4`, `off`, `toggle`, `status` and out-of-range rejection all work; reloading the udev rule made both brightness files `root:video 0660`. Both channels were left at 0.

## What is left

- Camera flash on capture: libcamera 0.7.2's simple pipeline has no flash controls, so `cam`/Snapshot still do not fire the flash automatically. The supported path is libcamera/app integration using the standard V4L2 flash subdev controls (for example, a libcamera flash control wired to `V4L2_CID_FLASH_LED_MODE`, `V4L2_CID_FLASH_STROBE` and `V4L2_CID_FLASH_TIMEOUT`). Do not emulate this by keeping the torch on during capture or by wrapping the shutter with a helper.
- An optional GNOME/Phosh quick-settings toggle; the generic `nord2t-flashlight` helper and `.desktop` launcher are already provided.
