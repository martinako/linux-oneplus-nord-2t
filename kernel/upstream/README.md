# Patches for MT6891-Mainline

The same changes as `kernel/patches`, prepared to be sent to
[MT6891-Mainline/linux](https://github.com/MT6891-Mainline/linux), branch `7.3.3-mt6893-oplus-op6893`
(`d3657cd`), as its maintainers asked in [issue #10](https://github.com/MT6891-Mainline/linux/issues/10).

The difference: changes to shared code only apply when `CONFIG_ARM64_OP6893_21881` is set, so other boards keep
their current behaviour:

- `op6893-boot.c`: the previous boot's log is kept only on the 21881.
- `simpledrm.c`: page flipping, the DSI connector type and the `simpledrm` driver name only on the 21881.
- `btmtk_btif_main.c`: only the 21881 waits for user space (`hci_start`); other boards register the device at probe, as before.
- `op6893-fbkick.c`: a `(u32)` cast to silence two clang warnings.

Status: each changed file builds with clang for the 21881 and the 21651 configurations, and the 21881 device tree builds.
The whole kernel has **not** been built or booted from this series yet.

```sh
git clone -b 7.3.3-mt6893-oplus-op6893 https://github.com/MT6891-Mainline/linux.git && cd linux
git am ../linux-oneplus-nord-2t/kernel/upstream/*.patch
```
