# Pitfalls

What cost the most time, in one list. Most of it should apply to other MT6893 / Dimensity 1200-1300 phones.

## Can damage the phone

| Do not | Why |
|---|---|
| Run the four A78 cores above 2200 MHz without a fast thermal guard | They reached 100 °C in seconds and the phone shut itself down. The kernel's own throttling (every 250 ms, one step at a time) is too slow. See [cpu.md](cpu.md) |
| Raise the speaker volume limit | Android protects the speakers with software that does not exist here. See [audio.md](audio.md) |
| Write to the LK, `nvram`, `nvdata`, `persist`, `protect*` or `proinfo` partitions | They hold the bootloader, the IMEI and calibration unique to your phone |
| Relock the bootloader with a modified system | It may never start again |

## Hangs the system

| Trigger | Cause | Solution |
|---|---|---|
| Changing the GPU frequency | Relocking MFGPLL hangs other MT6893 boards. Not tried on this one | No OPP table in the device tree: Panfrost stays at 350 MHz |
| Suspending with `console_suspend=Y` (the default) | Not known; the device callbacks are not to blame | `echo N > /sys/module/printk/parameters/console_suspend` |
| Suspending with the GPU already powered down by runtime PM | Not known | Hold a runtime PM reference before suspending, drop it afterwards |
| Setting a Wi-Fi country (`country=` in `wpa_supplicant`, `iw reg set`) | The driver's regulatory notifier takes a lock that cfg80211 already holds | Patch 0007 ignores the hint |
| Repainting the panel with the generic `fbkick` path | It rewrites layers and sends commands that this LK does not expect | Only repeat the frame trigger, as on board 21651 |
| Enabling Wi-Fi without `CONFIG_ARM64_OP6893_CONN_PREFLIGHT` | The driver takes the PMIC wrapper for another chip: panic at boot | Enable it |

## Freezes or reboots later

- **The screen stops after hours.** LK leaves the rounded-corner blocks (POSTMASK) reading their mask from memory that it
  does not reserve. Linux reuses those pages, and some contents stall the whole display path. Patch 0003 bypasses them.
- **The phone reboots 30 s after suspending.** LK leaves the hardware watchdog running, and the kernel feeds it only while awake.
  Give it to systemd (`RuntimeWatchdogSec=30`) and it is stopped during suspend.
- **It never really sleeps.** The Wi-Fi interrupt wakes it every second. Take `wlan0` down, *wait 5 s*, then suspend.

## Slow for no visible reason

- LK leaves the A78 cores at 730 MHz, and nothing says so: there is no cpufreq until you write a driver.
- With `console=ttyGS0` as the last console, `/dev/console` is the USB port. Every time systemd closes it, the kernel waits 15 s
  for the PC to read. Boot went from 50 s to 4 s by putting `console=tty0` last.
- After a crash, the safety fuses leave the phone at LK speed. Look for `/var/lib/nord2t-*.intent`.

## Misleading

- **Wi-Fi associates but the password "is wrong".** The chip uses one MAC address and Linux another; the key replies are lost.
  Setting the address again fixes it.
- **Wi-Fi fails with `status_code=16`** when Bluetooth is turned on right after it. Leave 10 s in between.
- **A Bluetooth mouse says `Paired: yes` and does nothing.** The kernel lacks the SMP channel. Turn the adapter off and on.
- **`Not charging` at 81-87 %** is the normal end of charge with LK's charger settings.
- **`make` does not rebuild the embedded device tree.** Delete `op6893-embed.dtb` and `op6893-dtb.o` in `arch/arm64/kernel` of the
  build folder, and check the `model` string.
- **Time during suspend**: `uptime` and `CLOCK_MONOTONIC` also advanced while asleep on this phone. Do not use their difference to tell whether it slept.
- **BusyBox in an initramfs has no `grep` or `cut`** until `busybox --install -s /bin` runs.
