# Audio

Two speakers, each with an Awinic amplifier (chip ID `0x1852`), on I²S 3.

> [!CAUTION]
> `nord2t-audio` limits both amplifiers to 30 (−15 dB). Android protects the speakers with software that does not exist here. Raising the limit can burn them.

## How it works

| | Left | Right |
|---|---|---|
| I²C address | `0x37` | `0x34` |
| Reset | GPIO 148 | GPIO 111 |

- AFE `mt8192-audio` and card `mt6893-mt6359`, already in the kernel tree.
- Awinic's GPL driver, v1.15.0. It is not copied here: `kernel/fetch-aw882xx.sh` downloads it from [ArmadaOS Freedom](https://github.com/ArmadaOS-Freedom/armadaos-freedom).
- `clk-op6893-audio.c` (patch 0009): only the audio clocks, on top of the clock tree that LK leaves.
- The amplifiers need the manufacturer's tuning file, `aw882xx_acf.bin`. See [firmware.md](firmware.md).
- Nothing starts with the kernel. `nord2t-audio.service` starts the clocks once SSH is up, so a failure cannot block the boot.

PipeWire plays at 48 kHz.

## Problems and solutions

- **`pll&clk check fail`.** DAPM saw no output after I²S 3 and did not power it, so the amplifiers had no clock. `I2S3_Out_Mux=Dummy_Widget` solves it.
- **The machine driver was written for another amplifier.** It called functions that only exist for the CS35L41; they are now skipped for the rest.
- **"Only one speaker sounds."** Both receive the same level (−26.2 and −26.0 dB). The bottom one is louder and masks the top one (hypothesis). Use the balance in Settings → Sound.

## How to check

```sh
systemctl status nord2t-audio
speaker-test -c 2 -t wav -l 1
```

## What is left

- Microphone, and headphones over USB-C.
- Speaker protection (temperature and excursion), the condition for raising the volume.
