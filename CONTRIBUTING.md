# Contributing

The most useful things right now:

1. **Follow the [guide](GUIDE.md) on another Nord 2T** and say how far you got, also if it all went well.
2. **Try the patches on another MT6893 phone.** The [pitfalls](docs/pitfalls.md) may save you a few hangs.
3. Anything under "What is left" in the [documentation](docs/README.md).

Issues and pull requests are welcome, in English or Catalan.

## When you report a problem

Say which phone model and firmware, which step, what you expected and what happened. `sudo dmesg`, `systemctl --failed` and `journalctl -b -p warning` help.

> [!IMPORTANT]
> **Remove private data before posting logs.** The kernel command line and `dmesg` hold your serial number (`androidboot.serialno`) and `ogauge_auth`.
> Also remove MAC addresses, Wi-Fi names and anything from `nvram`, `nvdata`, `persist` or `proinfo`: that is where the IMEI is.

## What cannot be accepted

- Files from the manufacturers: firmware, OTA, partition or boot images. See [firmware.md](docs/firmware.md).
- Changes that remove a limit in [pitfalls.md](docs/pitfalls.md) ("Can damage the phone") without measurements.

## Changes

- Change one thing at a time, and say what you measured and on which phone. Mark guesses as guesses.
- Kernel changes go in the patch for that subject, or in a new one at the end of `series`. The whole series has to apply on `d3657cd`.
- Scripts must pass `shellcheck -S error`.
