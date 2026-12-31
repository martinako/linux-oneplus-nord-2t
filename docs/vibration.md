# Vibration

Awinic AW8697 at `0x5a`, on GPIO 120/121 as a bit-banged bus. Reset on GPIO 110, interrupt on GPIO 135.

## How it works

`kernel/modules/nord2t_haptic.c` drives the motor with the vendor's sequence for motor 0815 (170 Hz). The booster is never enabled, and a play lasts 1 s at most.

The module registers an input device named `nord2t-haptic` with `EV_FF`/`FF_RUMBLE`, so `feedbackd`, the on-screen keyboard and other standard force-feedback clients can vibrate the phone. It uses the kernel's memoryless FF helper; the requested magnitude only gates the motor on/off, with the same fixed safe drive levels (60/125) and over-current limit as the legacy path. Effects stop at effect end/abort, input close, the 1 s cap, before system suspend, and on module remove/shutdown.

`device/rootfs/etc/udev/rules.d/70-nord2t-haptic.rules` tags the input device with `FEEDBACKD_TYPE=vibra` and `uaccess`; without it, Fedora's `feedbackd` does not treat `nord2t-haptic` as a haptic device and the session user cannot open its `/dev/input/event*` node.

The original sysfs interface is kept for `nord2t-vibrate`:

```sh
nord2t-vibrate 60      # milliseconds; for users in the wheel group
```

## Problems and solutions

- An under-voltage flag after power-on is left over from standby. It is cleared once the chip is active.

## How to check

The input device appears in `/proc/bus/input/devices` as `nord2t-haptic` with `EV_FF` and `FF_RUMBLE`. Test an effect with `fftest /dev/input/eventN` (from `linuxconsoletools`) or through `feedbackd`/the on-screen keyboard, and make sure the motor stops when the effect ends or is aborted.

On 2026-12-31 the module was loaded on the phone: `nord2t-haptic` registered as `/dev/input/event3` with `EV_FF`/`FF_RUMBLE`; a 150 ms effect played and auto-stopped, and a 300 ms effect aborted at 50 ms, with no driver errors in `dmesg`. `feedbackd` opened the device after the udev rule was installed, and its `theme-demo` feedback was triggered under the `quiet` profile (the profile with vibration feedbacks in the default theme). Normal Phosh use then produced haptic feedback, and the legacy `nord2t-vibrate 150` path still works.

To test through `feedbackd`/Phosh:

```sh
export XDG_RUNTIME_DIR=/run/user/1000
gsettings set org.sigxcpu.feedbackd profile "'quiet'"
fbcli -E theme-demo -w 2   # 1 s vibration through feedbackd
gsettings set org.sigxcpu.feedbackd profile "'full'"
```

Typing on the Phosh on-screen keyboard with the `quiet` profile also uses the `key-pressed`/`key-released` vibration events.

Earlier `nord2t-vibrate` checks: pulses of 20 to 400 ms ended without errors and the motor stopped by itself. The chip reports that it plays; **how strong it feels has not been checked**.

## What is left

- Scale vibration strength from the FF `strong_magnitude`/`weak_magnitude` values instead of fixed on/off drive levels.
