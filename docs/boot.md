# Boot

## How it works

1. The phone's own bootloader (LK) loads our `boot.img` from `boot_b`. Nothing else on the phone's boot chain is changed.
2. The image keeps the **stock header and stock DTB**, because LK needs its own DTB and DTBO. The kernel is ours, with the board's
   device tree and the initramfs built into it (`kernel/pack.py`).
3. Early code from MT6891-Mainline (`op6893-boot.c`, `op6893-fdt.c`) merges the memory layout and parameters that LK passes with the built-in device tree.
4. `kernel/initramfs/init` mounts `userdata` and starts Fedora (`/fedora`) or the Debian base system (`/`).
5. If neither is there, `rescue.c` opens a BusyBox shell on the USB serial port.

Both systems share one ext4 file system: Debian is at its root, Fedora in `/fedora`. Fedora sees the root as `/mnt/debian`, and `/home` is the same for both.

| To do this | Do this |
|---|---|
| Start Debian once | Hold a volume button for 3 seconds when the bootloader warning goes away |
| Start Debian from now on | `sudo nord2t-boot debian` |
| Go back to Fedora | `sudo nord2t-boot fedora` |
| Go to fastboot | `sudo systemctl reboot --reboot-argument=bootloader`, `rb` in the rescue shell, or volume down + power with the phone off |

**Safety fuses.** Each risky step creates a file before it starts and deletes it once all is well. If the file is still there on the next boot, that step is skipped.

| File | If it stays behind |
|---|---|
| `/var/lib/nord2t-fedora.intent` (in Debian) | Debian starts instead of Fedora |
| `/var/lib/nord2t-gpu.intent` | No GPU and no GNOME |
| `/var/lib/nord2t-cpu.intent` | CPU at LK speed: everything is slow |

## Problems and solutions

- **50 s to start, and shutdown hangs.** `console=ttyGS0` was last on the command line, so `/dev/console` was the USB port, and each `close()` waited
  `GS_CLOSE_TIMEOUT` (15 s) with nobody reading. With `console=tty0` last, the first system started in 3.9 s. Fedora with GNOME takes about 12 s.
- **`userdata` not found.** The initramfs called `grep`, `cut` and `sleep` before their BusyBox links existed.
- **No trace after a hang.** Early code cleared the ramoops buffer at each boot. Patch 0002 appends instead. On this phone it is of limited use:
  the same old content comes back on every boot, as if LK restored it (hypothesis).
- **Clock in the year 2086** the first time: the RTC driver counts years differently from Android (hypothesis). One NTP sync fixed it for good.

## How to check

```sh
systemctl is-system-running      # running
systemd-analyze                  # boot time
cat /etc/nord2t-boot /mnt/debian/etc/nord2t-boot 2>/dev/null
```

## What is left

- "Orange State" and the OnePlus/Android logos belong to LK. Removing the first means changing LK, which this project does not do.
- Showing a logo from the initramfs instead of a black screen.
