# Audio

Two speakers, each with an Awinic amplifier (chip ID `0x1852`), on I²S 3, and
the built-in main microphone through the MT6359 PMIC codec.

> [!CAUTION]
> `nord2t-audio` limits both amplifiers to 30 (−15 dB). Android protects the speakers with software that does not exist here. Raising the limit can burn them.

Status: **speaker playback and main microphone capture verified on a
OnePlus Nord 2T (2026-12-30)** with the microphone changes in
`0020-audio-mic.patch` and `0021-audio-mic-gain-settle.patch`. The microphone
is exposed as a PipeWire source (so desktop audio settings such as Phosh can
show it) through the UCM2 card config in
`device/rootfs/usr/share/alsa/ucm2/conf.d/Nord_2T/`.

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
- Playback is deliberately constrained to **48 kHz, 2 channels** (patch
  0020). The AW882xx pair fails its PLL/sysst check and plays silently at
  44.1 kHz or mono, so ALSA/PipeWire must convert to the fixed format. Opening
  the raw hw device with another format now fails instead of playing silence.
- Capture uses one DPCM front end (`Capture_1`, AFE `UL1`) and one back end
  (`Primary Codec`, AFE `ADDA` ↔ `mt6359-snd-codec-aif1` over MTKAIF).
- The main microphone is the MT6359 analog DCC mic on AIN0: AIN0 → left
  preamp/ADC → `UL1_CH1`, sent on both MTKAIF MISO lanes, so the stereo
  capture contains the same mono mic on both channels. The machine driver
  selects the codec muxes and AFE matrix switches in its delayed work after
  card registration.
- Playback is on PCM device 0 (`hw:0,0`) and capture on a separate PCM device
  1 (`hw:0,1`). The UCM2 card config `conf.d/Nord_2T/` declares the Speaker
  and Internal Microphone devices so PipeWire/ACP creates both the sink and
  the source without touching the kernel-programmed routing. The directory
  name comes from ALSA's card driver string `Nord_2T` (shown in
  `/proc/asound/cards`; the kernel driver is `mt6893_mt6359`). It is plain
  ALSA UCM data, so any distro with `alsa-ucm-conf` and PipeWire/WirePlumber
  can use it.
- MT6359 capture fixes in patch 0020 (from the vendor OPlus quirks):
  `ldo_vaud18` is always on (1.8 V), MICBIAS0/2 are set to 2.5 V,
  DCC preamp enable is set at codec probe and kept on across stream stop
  (`ALPS07475854` silent-mic workaround), and the ADC RC calibration is
  restarted if it lands on a rail.
- Patch 0021 sets the main microphone preamp (`PGA1 Volume`, 6 dB steps) to
  **24 dB** by default: mainline left it at 0 dB, while the vendor driver
  starts at 18 dB and forces 24 dB for voice wakeup. The control remains
  writable (`0`–`4` = 0–24 dB) if loud sources clip.
- Patch 0021 waits 200 ms after DCC precharge-off on the ADC power-up path
  before capture starts. Without it the DCC preamp/ADC DC settling transient
  is recorded as a loud decaying click/offset at the start of every capture
  (much worse at 24 dB gain). The delay adds ~200 ms to capture start only.

## Problems and solutions

- **`pll&clk check fail`.** DAPM saw no output after I²S 3 and did not power it, so the amplifiers had no clock. `I2S3_Out_Mux=Dummy_Widget` solves it.
- **The machine driver was written for another amplifier.** It called functions that only exist for the CS35L41; they are now skipped for the rest.
- **"Only one speaker sounds."** Both receive the same level (−26.2 and −26.0 dB). The bottom one is louder and masks the top one (hypothesis). Use the balance in Settings → Sound.
- **No sound at 44.1 kHz (and the first espeak test was mono).** The AW882xx
  `sysst` check failed (`reg_check fail … 0x0011/0x0295`) because the PLL only
  locks at 48 kHz and both I²S slots are needed. Patch 0020 constrains playback
  to 2 channels / 48 kHz. `aplay -D plughw:0,0` now converts; raw `hw:0,0`
  with other formats is rejected.
- **Microphone probe failed / capture was silent.** The board DTS had no MT6359
  `audio-codec` child, so `mt6359-sound` failed probe; patch 0020 adds it,
  the MTKAIF pinctrl states and the capture links. After that capture was
  still digital silence: VAUD18 was not enabled (dummy DAPM supply), mic bias
  was 1.9 V instead of the vendor's 2.5 V, and DCC preamp enable was toggled
  per stream. Patch 0020 fixes those; dmesg should show
  `MTKAIF calibration done, phase 4/3/3`.
- **Microphone capture is very quiet.** Mainline initializes the MT6359 mic
  preamp to 0 dB; raising `PGA1 Volume` to `4` (24 dB) increased captured
  speech ~16× in an acoustic loopback (still below full scale). Patch 0021
  makes 24 dB the boot default.
- **Capture starts with a click/DC offset.** The first ~300 ms of a recording
  contained a decaying DC step that clipped at 24 dB PGA. Patch 0021 settles
  the DCC preamp/ADC before the stream starts; on image #35 the first 100 ms
  is normal noise floor (RMS ~19–34, peak ~176, mean ~0) instead of the old
  clipped transient (peak 32767).
- **Desktop PipeWire saw no audio devices.** The `neo` user was not in the
  `audio` group (`/dev/snd/*` is `root:audio 0660`). `device/install-fedora.sh`
  now adds `audio`, and the phone user was updated; ALSA capture/playback as
  `neo` works.
- **The microphone did not appear in Phosh audio settings.** With no UCM card
  definition, WirePlumber/ACP fell back to the generic `stereo-fallback`
  profile, which opens only `hw:0` (Playback_1). The capture PCM is a separate
  device (`hw:0,1`, Capture_1), so only the speaker sink was created and
  PipeWire had no source for Phosh to show. The UCM2 config in
  `device/rootfs/usr/share/alsa/ucm2/conf.d/Nord_2T/` fixes this: `wpctl
  status` now lists `Built-in Audio Speaker` and `Built-in Audio Internal
  Microphone`, both with `api.alsa.open.ucm = "true"`.

## How to check

```sh
systemctl status nord2t-audio
# 48 kHz stereo playback
aplay -D hw:0,0 /path/to/48k-stereo.wav
# capture: 48 kHz stereo S16_LE from the microphone
arecord -D hw:0,1 -f S16_LE -r 48000 -c 2 -d 5 /tmp/mic.wav
# microphone preamp gain (0..4 = 0..24 dB)
amixer -c 0 cset name='PGA1 Volume' 4
dmesg | grep -E 'MTKAIF|mt6359'
# desktop PipeWire: sink + source, then capture through PipeWire-Pulse
wpctl status
gst-launch-1.0 -q -e pulsesrc num-buffers=100 ! audioconvert ! audioresample \
  ! audio/x-raw,format=S16LE,channels=2,rate=48000 ! wavenc \
  ! filesink location=/tmp/pw-mic.wav
```

To generate a 48 kHz stereo prompt with `espeak-ng`, write a 22.05 kHz mono
WAV and resample it to 48 kHz stereo (or play through a rate-converting client);
this is how the mic loopback was verified. A recording of the prompt played
through the speakers showed the spoken signal, then the quiet noise floor, and
later speech/taps in the same file.

## What is left

- Headphones over USB-C.
- Secondary/third microphone paths (`PGA_R`/`PGA_3`, other AINs/MTKAIF channels)
  are not mapped yet; only the main AIN0 mono path is wired.
- Speaker protection (temperature and excursion), the condition for raising the volume.
