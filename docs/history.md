# How this port was made

*[Català](historia.ca.md)*

The road from a stock Android phone to Fedora with GNOME, step by step. It took about two weeks, from 14 to 26 December 2026.
The notes, scripts and test logs from the early stages are kept, unedited and in Catalan, in [`history/`](../history).

The work was done with AI tools: Codex and ChatGPT for the first analysis and reviews, Claude in a chat for the audit and stages A0 to B4,
and Claude Code on a laptop, with the phone connected over USB, from B4 to the finished system.

## Rules that were kept all the way

- **One small, checkable change per test.** Each test had a goal, a way to tell success from failure, and a way back.
- **Every claim says where it comes from**: this phone, another Nord 2T, another MT6893 board, official source code, or a hypothesis.
- **Nothing written to the phone without a backup and a way to recover.** The bootloader, `nvram`, `nvdata`, `persist` and `proinfo` were never touched.

## 1. Audit (14 December, nothing touched)

A read-only study of public code and documentation, to decide whether this was possible and how.
[`history/docs/auditoria-fase1.md`](../history/docs/auditoria-fase1.md)

- **No public record of a non-Android Linux kernel booting on a Nord 2T.** The closest proofs were sister boards with the same chip
  (realme GT Neo, OPlus projects 20615 and 21651), supported by [MT6891-Mainline](https://github.com/MT6891-Mainline/linux), and they used realme's bootloader, not OnePlus's.
- Facts from another Nord 2T owner ([esp0xdeadbeef/oneplus-nord2t-karen](https://github.com/esp0xdeadbeef/oneplus-nord2t-karen)):
  `fastboot boot` does not run anything on this phone (it returns with `lk_crash`), the stock kernel has no `kexec`, but an image written to `boot_b` does boot.
- Two possible roads: **A**, keep the stock 4.19 kernel and change only what runs after it; **B**, bring up the modern MT6891-Mainline kernel (7.3) on the Nord 2T board.
  Plan: test A first, to learn whether the bootloader accepts our images at all; aim for B in the long run.
- The analysis that came before had mistakes (wrong kernel branch and config, a misread battery gauge, a wrong board name). They were corrected, and the audit itself was reviewed again.

## 2. Unlock, root and backup (14 December)

- Firmware updated to `CPH2399_14.0.0.3102(EX01)`; the full OTA was checked by MD5 and its `boot`, `dtbo` and `vbmeta` images extracted.
  A first copy over ADB arrived corrupted: always check the MD5 after a large `adb pull`.
- Bootloader unlocked (this erases the phone), root with Magisk on `boot_b`.
- **Backup of every partition** that holds unique data (IMEI, calibration) or the boot chain. It stays private and is not in this repository.
- With root, the reserved memory set up by the bootloader was read: the `pstore` area (`0x48090000`, `0xe0000`) and the framebuffer (`0x76e10000`)
  are **exactly** what the MT6891-Mainline kernel expects. This removed the main blocker of road B.

Device data: [`history/docs/dispositiu.md`](../history/docs/dispositiu.md)

## 3. A0 and A0.1: our own `/init` on the stock kernel (14 December)

[`history/docs/prova-a0.md`](../history/docs/prova-a0.md), code in [`history/a0`](../history/a0)

- **A0**: the stock kernel and device tree, byte for byte, with a ramdisk that holds only our own `/init` written in C.
  It mounts the basic file systems, creates a USB serial port through configfs, writes "alive" every 2 seconds and reboots to fastboot after 120 s.
  **It worked**: the bootloader accepts an image with our ramdisk, and our code runs.
- **A0.1**: a static BusyBox was added, and the USB port became an **interactive shell**. It is the ancestor of today's rescue shell.
- **A1** (building the stock 4.19 kernel from OnePlus's source) was prepared by Codex but set aside: road B worked first.

## 4. Road B: the modern kernel

The Nord 2T board (`21881`) was added to MT6891-Mainline, starting from the 21651 board. Scripts: [`history/b`](../history/b)

| Stage | Date | Goal | Result |
|---|---|---|---|
| **B1** | 14 Dec | First boot of Linux 7.3.3, with the A0.1 shell | **Worked**: USB, UFS storage, 8 CPUs, thermal sensors, reboot to fastboot |
| **B2** | 24 Dec | Read the battery | **Worked**. The battery has **two cells in series** (8.4 V, not 4.2 V); the first test stopped on a single-cell safety limit, which was a false alarm. The charger charges on its own, slowly (~286 mA), with no software control |
| **B3** | 24 Dec | Text on the screen, using the image the bootloader leaves | **Hung**. A diagnostic build (B3a) showed that the framebuffer was fine and that the part that refreshes the panel (`fbkick`) caused the hang. Set aside |
| **B4** | 24 Dec | Debian on the `userdata` partition, with SSH over USB | Android erased on purpose. The first try fell back to the rescue shell: Debian was not found |

Problems on the way: the console over USB repeated commands (ModemManager on the PC was probing the port); a script turned `/dev/ttyACM0` into
a regular file when the phone was not plugged in; reusing a build folder kept an old device tree inside the kernel.

## 5. From Debian to Fedora with GNOME (24-26 December)

At this point work moved to **Claude Code on the laptop**, which could talk to the phone's console directly instead of through copy and paste.
The kernel went from stage b4 to b28. In order, roughly:

1. **B4 fixed**: the initramfs called `grep` and `cut` before BusyBox had created them. Debian started, with SSH over USB.
2. **Boot time** from 50 s to 4 s, by not leaving the USB port as the last console. See [boot.md](boot.md).
3. **Screen**: the hang was the generic panel refresh. Repeating only the bootloader's frame trigger, as on board 21651, fixed it.
   A later freeze after hours came from memory the bootloader uses but does not reserve. See [display.md](display.md).
4. **Touch, GPU (Panfrost), CPU speed**: the bootloader leaves the big cores at 730 MHz; a small driver raises them, with a fast thermal guard
   after they reached 100 °C. See [touch.md](touch.md), [gpu.md](gpu.md) and [cpu.md](cpu.md).
5. **Wi-Fi, Bluetooth and speakers**, with firmware taken from the official update. See [wifi.md](wifi.md), [bluetooth.md](bluetooth.md) and [audio.md](audio.md).
6. **Desktop**: Debian with XFCE came first; Fedora 45 with GNOME turned out better for touch, and Debian stayed as the rescue system. See [desktop.md](desktop.md).
7. **Suspend** (about 5 % of battery per hour) and **vibration**. See [suspend.md](suspend.md) and [vibration.md](vibration.md).

Then the work was split into clean patches and install scripts, and published as this repository.

## What is in `history/`

| Folder | Contents |
|---|---|
| `history/docs` | The audit, device data, the task given to Codex for A1, and one page per test (A0, B1-B4) |
| `history/registres` | Test logs, one per session, with what was seen and the conclusions |
| `history/a0` | `/init` in C and the script that builds the A0 image from the stock one |
| `history/a1` | Stock kernel configuration `.3102`, read from the phone |
| `history/b` | Build and packing scripts, the board's first device tree and patch, and the B2-B4 test scripts |

These files show how things were at each moment, mistakes included. To install, use [GUIDE.md](../GUIDE.md), not these scripts.
