# Vibration

Awinic AW8697 at `0x5a`, on GPIO 120/121 as a bit-banged bus. Reset on GPIO 110, interrupt on GPIO 135.

## How it works

`kernel/modules/nord2t_haptic.c` is a small driver with the vendor's sequence for motor 0815 (170 Hz). The booster is never enabled, and a play lasts 1 s at most. It has no input device: it is one file.

```sh
nord2t-vibrate 60      # milliseconds; for users in the wheel group
```

## Problems and solutions

- An under-voltage flag after power-on is left over from standby. It is cleared once the chip is active.

## How to check

`nord2t-vibrate 200` ends without errors. Pulses of 20 to 400 ms did, and the motor stopped by itself. The chip reports that it plays; **how strong it feels has not been checked**.

## What is left

- The standard force-feedback interface (`FF_RUMBLE`), so that `feedbackd` and the on-screen keyboard can use it.
