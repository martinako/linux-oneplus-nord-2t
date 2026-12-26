# GPU

Mali-G77 MC9 (`0x9080`), **fixed at 350 MHz**, with the Panfrost driver.

## How it works

- `nord2t-graphics.service` loads `panfrost`, moves the screen from `simplefb` to `simpledrm`, and restarts `logind` before GDM starts.
- The modules are in `/usr/local/lib/nord2t/<kernel>/gpu`, **not** in `/lib/modules`: udev would load them at boot and a GPU failure could keep the phone from starting.
- Mesa does not know this GPU. `device/mesa-g77.sh` builds Fedora's own version with one more line in its table of models, and puts it first with `ld.so.conf.d`.
- `idle_off` (a parameter of `panfrost`, patch 0010) powers the GPU down when it draws nothing.

| Off-screen fractal, 1024x1024 | Frames/s |
|---|---|
| CPU (`llvmpipe`), at bootloader speed | 102 |
| Mali-G77 (Panfrost) | 468 |

## Problems and solutions

- **Frequency.** Other MT6893 boards hang when it changes, so the device tree has no OPP table and Panfrost never touches the PLL. It does set the voltage: 600 mV, the vendor's value for 350 MHz.
- **The GPU was always on.** `panfrost_device_init()` takes a runtime PM reference that nothing drops. `idle_off=1` drops it: from 100 % active to 0-11 %.
- **GNOME did not start (`AccessDenied`).** `logind` started before the `drm` module existed, so its device rules did not cover it. Restarting `logind` after loading the module solves it.
- **`simpledrm` and `simplefb` share a driver name.** `simpledrm` is renamed to be able to load it as a module.
- **Kconfig** does not allow `DRM_SIMPLEDRM=m` with `FB_SIMPLE=y`. `install/2-build.sh` builds the modules in a second pass and checks that `System.map` does not change.
- **Suspend** with the GPU powered down fails now and then. See [suspend.md](suspend.md).

## How to check

```sh
glxinfo -B | grep renderer       # Mali-G77 (Panfrost); llvmpipe means the CPU is drawing
sudo python3 tools/gpu-test.py /tmp/gpu.raw 10
```

## What is left

- The G77 entry should go to upstream Mesa.
- Higher frequencies, video decoding in hardware, Vulkan.
- How much battery `idle_off` saves has not been measured.
