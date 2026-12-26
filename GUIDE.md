# Installation guide

**English** · [Català](GUIA.ca.md)

How to put Fedora on a OnePlus Nord 2T, step by step, and how to go back to Android.

> [!CAUTION]
> - **Everything on the phone is erased.** Android does not start while Linux is installed.
> - **You lose the warranty, and the phone can end up unusable.** You do this at your own risk.
> - Only tested on **one** phone: `CPH2399` with firmware `14.0.0.3102(EX01)`. With another model or version, **do not do it**.
> - No calls, mobile data or cameras. Do not use it as your main phone.

## What has been tested

| Part | Tested |
|---|---|
| Kernel, drivers and services | Yes, in daily use on the original phone. Here they have new file names and translated comments |
| Steps 1 and 2: extract and build | Yes, from scratch. An image built with the previous layout of these scripts runs on the original phone; the one from this exact version has been built but not started |
| Step 3: base system | With an earlier version of the script |
| Step 4: write to the phone | The same commands by hand, not the whole script |
| Steps 5 and 6: Fedora and Mesa | With an earlier version of the scripts, on the original phone. This version of step 5 has only been run on a PC with ARM emulation, without the part that creates the user |
| The whole guide, start to end, on a freshly erased phone | **No. If you do it, please [say how it went](CONTRIBUTING.md)** |

## What you need

- A PC with Ubuntu or Debian (x86_64), about 40 GB free, and NetworkManager
- A good USB cable, straight into the PC, without a hub
- Battery above 50 %
- The full official OTA `CPH2399_14.0.0.3102(EX01)`, as a `.zip`. MD5: `a0bc55bb8b50fd1deb468365a5a7d168`

```sh
sudo apt install git clang lld llvm make flex bison bc libssl-dev libelf-dev python3 curl xz-utils \
    gcc-aarch64-linux-gnu libc6-dev-arm64-cross erofs-utils adb fastboot
```

Also [`payload-dumper-go`](https://github.com/ssut/payload-dumper-go/releases) in a folder of your `PATH` (tested with 2.1.0).

```sh
git clone https://github.com/martinako/linux-oneplus-nord-2t.git
cd linux-oneplus-nord-2t
```

Everything is done in `~/nord2t-work`. To use another place: `export WORK=/some/other/place`.

Choose your user name on the phone, in lower case. The scripts read it from here, so use the same terminal for all the steps:

```sh
export PHONE_USER=yourname
```

An SSH key is recommended (`ssh-keygen -t ed25519` if you have none): step 3 copies the public one.

## Before you start: backup and unlock

1. Update the phone to version `.3102`: *Settings → About device*.
2. Copy anything you want to keep off the phone.
3. In *Developer options*, turn on **OEM unlocking** and **USB debugging**.
4. Unlock the bootloader. **This step already erases the phone:**

   ```sh
   adb reboot bootloader
   fastboot flashing unlock
   ```

   Confirm on the phone with the volume and power buttons. From now on an "Orange State" warning appears at each start. That is normal.
5. Set Android up again, without anything important, and turn **USB debugging** back on.

Strongly recommended if you know how: with root access, copy the partitions `nvram`, `nvdata`, `nvcfg`, `persist`, `protect1`, `protect2` and `proinfo`. They hold the IMEI and calibration that are **unique** to your phone, and nobody can give them back to you. This guide never writes to them, but they are the only thing that the OTA cannot restore. Do not share them.

## Installation

### 1. Extract the manufacturer's files

```sh
bash install/1-extract.sh ~/Downloads/ota.zip
```

Takes the original `boot.img` and the Wi-Fi, Bluetooth and speaker files out of the OTA. [Which ones, and why](docs/firmware.md).

### 2. Build the kernel

```sh
bash install/2-build.sh
```

From a few minutes to over an hour, depending on the PC. It leaves `nord2t-boot.img`.

### 3. Create the base system

```sh
bash install/3-debian.sh
```

A small Debian without a desktop. Fedora is installed from it, and it stays as the **rescue system**. It asks for `sudo` and for the password that you will use on the phone.

### 4. Write it to the phone

**From here on the phone is erased.** With Android running and connected over USB:

```sh
bash install/4-flash.sh
```

It checks model, version and battery, and asks you to type `ERASE`. It only writes to two partitions: `userdata`, and the `boot` of the active slot. When it ends, the phone answers at `10.15.19.1` over the cable. Its screen shows only text.

### 5. Install Fedora

```sh
bash install/5-fedora.sh
```

Downloads the official Fedora 45 image, checks it, and installs GNOME on the phone using the PC's Internet connection. By default it is in English, with a US keyboard and the PC's time zone. To change that:

```sh
SYS_LANG=ca_ES.UTF-8 SYS_KEYBOARD=es+cat SYS_TZ=Europe/Madrid bash install/5-fedora.sh
```

### 6. Build the graphics library

```sh
bash install/6-gpu.sh
```

Mesa does not know this GPU yet, so the phone builds its own. It takes a good while: leave it plugged in. Then restart it:

```sh
ssh -t $PHONE_USER@10.15.19.1 sudo reboot
```

GNOME's login screen should appear. Choose the Wi-Fi network in the menu at the top right.

## Everyday use

- **Power button**: one press turns the screen off and locks it. After a minute, the phone suspends if it is not plugged in. Hold it to power off.
- **Press and hold** on a window: right click, or drag if you move the finger.
- **Rotate**: the "Rotate screen" application.
- **Start the rescue system**: hold a volume button for 3 seconds when the bootloader warning goes away. It has no desktop: log in with `ssh` over the cable.
- **Updates**: Fedora updates normally. The kernel comes from this repository, and Mesa stays at its version, because Fedora's does not know the GPU.

## Going back to Android

1. Enter fastboot: with the phone off, **volume down + power**.
2. Put the original `boot` back in the slot you wrote to, and erase Linux:

   ```sh
   fastboot getvar current-slot          # normally "b"
   fastboot flash boot_b ~/nord2t-work/stock/boot.img
   fastboot -w
   fastboot reboot
   ```

**Do not lock the bootloader again** unless you have checked that the whole system is the original one: the phone might never start again.

## If something goes wrong

| What happens | What to do |
|---|---|
| It does not respond at all | Hold **power + volume up** for about 10 seconds to turn it off, and enter fastboot |
| No answer at `10.15.19.1` | Try another cable. If `/dev/ttyACM0` appears, open a console: `sudo picocom /dev/ttyACM0` |
| Debian starts instead of Fedora | Fedora did not reach the desktop last time. See why in `/fedora/var/log/journal` (`sudo journalctl -D /fedora/var/log/journal -e`) and try again with `sudo nord2t-boot fedora` |
| Black screen, but SSH works | `systemctl status nord2t-graphics`. After a crash: `sudo rm -f /var/lib/nord2t-gpu.intent` and restart |
| Everything is slow after a crash | The CPU speed was turned off as a precaution. `sudo rm -f /var/lib/nord2t-cpu.intent` and restart |
| No sound | `systemctl status nord2t-audio` |
| No Wi-Fi | `systemctl status nord2t-wifi` |

## Limits you must not remove

Android protects the hardware with software that does not exist here. These limits stand in for it:

- **Speaker volume**, in `nord2t-audio`: raising it can burn them.
- **2600 MHz and the thermal guard**, in `kernel/modules/nord2t_cpu.c`: without the guard, the four big cores reached 100 °C in seconds and the phone shut itself down.
- **GPU at 350 MHz**: changing it has hung other boards with the same chip.

More in [pitfalls](docs/pitfalls.md).
