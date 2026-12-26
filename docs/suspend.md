# Suspend

`s2idle` (`echo freeze > /sys/power/state`). It works, but only with all of the conditions below, so the usual systemd targets are masked and `nord2t-screen` does it.

## How it works

`nord2t-screen` handles the power button:

- One press turns the screen off and locks the session, or turns it on. A long press powers off.
- The screen also goes off after 10 minutes without use, unless a video or anything else asks to keep it on.
- One minute later, the phone suspends, if it is not plugged in, charging or playing sound, and no program objects.

Before suspending it does this, and undoes it afterwards:

| Step | Without it |
|---|---|
| systemd owns the watchdog (`RuntimeWatchdogSec=30`) | The phone reboots after 30 s |
| `console_suspend=N` | It hangs: 2 of 2 attempts |
| `idle_off=0` in `panfrost` | It hangs now and then (cycles 9, 6 and 2) |
| `wlan0` down, then a wait of 5 s | It wakes up every second: 24 of 25 sleeps lasted about 1 s |

With all of them and deep CPU idle: 38 short cycles and one of 600 s, no failures. In daily use it has slept 6 h 20 min in one go, and the power button woke it up.

## How the causes were found

- `pm_test` (`freezer`, then `devices`) told the console problem apart from real suspend. `CONFIG_DPM_WATCHDOG` showed that no device callback was stuck.
- Changing one variable per series of cycles pointed to the GPU: 46 of 46 with `idle_off=0`, failures with 1. The mechanism is not known.
- `/proc/interrupts` before and after each sleep pointed to `wlan0`: its driver arms the interrupt with `enable_irq_wake`.
- An SSH timeout does not mean a hang: USB disconnects during suspend. Look at `uptime -s` and `/sys/power/suspend_stats`.

## How to check

```sh
journalctl -u nord2t-screen      # "woken by the button: slept 178 s in 2 times"
grep . /sys/power/suspend_stats/{success,fail}
```

## What is left

- **It still uses too much**: 85 % to 55 % in 6 h 20 min, about 90 mA, against 200-230 mA awake with the screen off. A phone should use a few mA. What stays on has not been looked into.
- Deeper states (MCUSYS off) need the vendor's power manager.
- The phone has no network while asleep: no notifications.
