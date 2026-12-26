# Development

## Layout

| Folder | Contents |
|---|---|
| `kernel/patches` | Patches on MT6891-Mainline `d3657cd` (Linux 7.3.3), in the order of `series` |
| `kernel/config` | Kernel configuration |
| `kernel/modules` | Modules built apart: CPU speed and vibration |
| `kernel/initramfs` | `init`, and the rescue shell |
| `device/rootfs` | Our files, at the same path as on the phone |
| `device/*.sh` | Scripts that run on the phone |
| `install` | Scripts that run on the PC, in order |
| `tools` | Tests |

## Kernel patches

| Patch | Subject |
|---|---|
| 0001 | The board: storage, USB, clock, watchdog |
| 0002 | Keep the previous boot's log |
| 0003, 0004 | Display: `fbkick` and `simpledrm` |
| 0005 | Touch |
| 0006 | Fuel gauge and charger bus |
| 0007 | Wi-Fi |
| 0008 | Bluetooth |
| 0009 | Audio |
| 0010 | GPU |
| 0011, 0012 | CPU throttling and idle |
| 0013 | Vibration |

```sh
git clone https://github.com/MT6891-Mainline/linux.git && cd linux
git checkout d3657cd7bbeb18322d29a3575829aa8271882fb9
while read -r p; do git apply ../linux-oneplus-nord-2t/kernel/patches/$p; done < ../linux-oneplus-nord-2t/kernel/patches/series
```

They were split by subject from one tested patch. Only the complete series has been built and run, not each step.

## Try a kernel without losing the previous one

`install/2-build.sh` can be run again after a change and only rebuilds what is needed. Then, in fastboot:

```sh
fastboot getvar current-slot          # must be b
fastboot flash boot_b nord2t-boot.img
```

Keep the last image that worked. New modules go to `/usr/local/lib/nord2t/<kernel version>`: start Debian and run step 5 again.

## Debugging

- **USB serial console**: `sudo picocom /dev/ttyACM0`. Stop `ModemManager` on the PC first, because it probes the port.
- **Before the system starts**: kernel log on the same port.
- **Hung?** Hold power + volume up for about 10 s to force it off.
- **Reading MediaTek registers** from Linux and comparing with the vendor code explained most problems here. Change one thing at a time.

## Sources

- Vendor kernel: [OnePlusOSS/android_kernel_oneplus_mt6893](https://github.com/OnePlusOSS/android_kernel_oneplus_mt6893)
- Base kernel: [MT6891-Mainline/linux](https://github.com/MT6891-Mainline/linux)
