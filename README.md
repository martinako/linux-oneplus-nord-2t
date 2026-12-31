# Linux on the OnePlus Nord 2T

**English** · [Català](README.ca.md)

**Fedora 45 with GNOME running natively on a OnePlus Nord 2T**, with a Linux 7.3 kernel and no Android underneath. The phone starts straight into the desktop and works as a small computer, with a finger or with a Bluetooth keyboard and mouse.

![OnePlus Nord 2T running Fedora 45 and GNOME, with fastfetch in the terminal](images/fedora.jpg)

It is not an emulator, Termux or a container inside Android. OnePlus' own bootloader starts our kernel, and the kernel starts Fedora from internal storage.

> [!WARNING]
> Tested on **one phone**. Installing it **erases everything**, and a mistake can leave the phone unusable. Calls, mobile data and cameras do not work. Read the whole [guide](GUIDE.md) first.

## What works

| | | |
|---|---|---|
| Boot, storage, USB | ✅ | From `boot_b`, with the stock bootloader. Network and SSH over the cable |
| Display | ✅ | 60 Hz without tearing, brightness |
| Touch | ✅ | Also rotated |
| GPU | ✅ | Mali-G77 with Panfrost, fixed at 350 MHz |
| CPU | ✅ | 8 cores, up to 2600 MHz, with thermal guard and deep idle |
| Wi-Fi and Bluetooth | ✅ | MediaTek MT6635 |
| Speakers | ✅ | Both, with limited volume |
| Suspend | ✅ | After a minute with the screen off; the power button wakes it. Uses about 5 % of the battery per hour |
| Battery | ✅ | About 7 hours with the screen on |
| Charging | ⚠️ | Slow (300 mA), not controlled from Linux |
| Vibration | ⚠️ | From the command line only |
| Microphone | ✅ | Main mic, visible in PipeWire and desktop audio settings |
| Automatic rotation, hardware video decoding | ❌ | |
| Calls, mobile data, cameras, GPS | ❌ | Not worked on |

## Install it

You need a OnePlus Nord 2T `CPH2399` with firmware `14.0.0.3102(EX01)`, and a PC with Ubuntu or Debian. Follow the **[installation guide](GUIDE.md)**: it also explains how to go back to Android.

There is no image to download. The kernel needs files that belong to the manufacturers, and the scripts take them from the official update.

## Porting to another phone?

- **[Pitfalls](docs/pitfalls.md)**: what hangs, overheats or misleads on this chip (MT6893, Dimensity 1200/1300).
- **[Technical documentation](docs/README.md)**: how each component works, what went wrong and why.
- **[Kernel patches](kernel/patches)**, split by subject, on top of MT6891-Mainline.
- **[How it was made](docs/history.md)**: the road from stock Android to Fedora, step by step, with the early scripts and test logs.

Tried it, or got something else working? See [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits

- [MT6891-Mainline](https://github.com/MT6891-Mainline/linux): the kernel this is built on. Without it, there would be no project
- [OnePlus](https://github.com/OnePlusOSS), for publishing the original kernel source
- [ArmadaOS Freedom](https://github.com/ArmadaOS-Freedom/armadaos-freedom), for the speaker driver on recent kernels
- Fedora, Debian, GNOME, Panfrost and Mesa

Made by [@martinako](https://github.com/martinako) with the help of AI tools (Claude, Codex and ChatGPT).

## License

[MIT](LICENSE), except the kernel patches, configuration and modules (`kernel/patches`, `kernel/config`, `kernel/modules`), which are [GPL-2.0](LICENSES/GPL-2.0.txt) like Linux.

This project is not affiliated with OnePlus, MediaTek or Fedora.
