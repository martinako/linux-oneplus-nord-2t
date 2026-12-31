# Camera bring-up (MT6893 / OnePlus Nord 2T)

Status: **bring-up active (2026-12-30)** — camera-verified image
`8c2ce8f4…` (#36, built from the pre-cleanup 0001–0042 series, reviewer PASS;
`boot_b` only; rollback image `51bf719b…` #35 kept) has both rear cameras, the
IMX615 front camera (fan53870 LDO7/LDO1, libcamera support and `imx615.yaml`),
IMX766 AK7377 contrast AF, libcamera/PipeWire and audio capture. Current
`boot_b` image `937dbf68…` (#38) adds `0022-flashlight.patch` (MT6360 flash
LEDs and V4L2 flash subdevs, verified in `docs/flashlight.md`); its camera DT
is unchanged. The cleaned series `0001`–`0022` produces the same patched
kernel source as image #36 plus flashlight support:
- IMX355 on CSI port 1 / SENINF MUX 0 / CAM MUX 3 / D-PHY 4 lanes streams
  through SENINF→CAMSV0 to `/dev/video0`; 1280x720 16-bit RG10 regression
  passed, and full-resolution 3280x2464 (processed 3276x2464) now works with
  the 32 MiB contiguous-buffer limit.
- IMX766 on CSI port 2 / SENINF MUX 0 / CAM MUX 3 / C-PHY 3 lanes streams
  through the same path; 2048x1152 16-bit RG10 test-pattern and real frames
  capture cleanly, and the 4096x3072 30 fps full-FOV mode (798.17 MHz C-PHY,
  624 MHz CAM clock) captures raw and processed 4092x3072 frames.
- IMX615 (front, cam1) uses a new local driver on I2C4 at 7-bit 0x10, CSI port
  0 / SENINF MUX 0 / CAM MUX 3 via SENINF input port 2, D-PHY 4 lanes, 24 MHz
  CMMCLK0 (GPIO149 / `CLK_TOP_CAMTG_SEL` 211 + CAMTG gate), reset GPIO143,
  AVDD fan53870 LDO7 2.9 V and DVDD fan53870 LDO1 1.1 V. Modes are custom2
  1640x1232 @30 fps (4x4 binned) and custom5 3280x2464 @30 fps (2x2 binned),
  with libcamera front/90° properties and provisional IMX355 CCM tuning.
  On image #36 raw test-pattern (0/0x3FF0, low4=0) and real captures pass for
  both modes; `cam -l` lists the front camera, `cam` processes 1280x720 @30 fps
  and 3276x2464 full-resolution PPMs, and PipeWire exposes/captures
  `Built-in Front Camera`.
- 8192x6144 50 MP is not reachable through CAMSV0 (max width 5376 in the
  driver, 96 MiB raw frame needing order-15 contiguous memory) without a
  different ISP path.
- `libcamera` simple pipeline + GPU SoftISP+debayer (`mode: gpu`) + PipeWire
  expose all three cameras: `imx615` sensor@10 (front) and `imx766` sensor@10
  / `imx355` sensor@1a (rear). CPU debayer remains as fallback.

Raw capture uses the mainline `imx355` driver, the local `imx766` and
`imx615` drivers, `nord2t_fan53870` and MT6893 SENINF/CAMSV drivers. Goal is
the standard Linux camera stack so normal apps work: V4L2 → libcamera →
PipeWire camera portal.

## Current kernel patch series (cleaned 2026-12-30)

`0014`–`0022` replace the earlier incremental `0014`–`0042` patches without
changing the final patched kernel source:

- `0014-camera-mt6893-support.patch`: MT6893 camera clocks, CAM power-domain
  ACK, arm64 max-page-order, V4L2 subdev streams API, CAMTG clock support.
- `0015-camera-mt6893-isp.patch`: MT6893 SENINF/CAMSV media drivers, D-PHY/
  C-PHY, 16-bit CAMSV output, routing and teardown guards.
- `0016-camera-imx766.patch`: IMX766 sensor driver and Kconfig/Makefile,
  including optional per-unit QSC calibration loaded from firmware.
- `0017-camera-ak7377.patch`: AK7377 VCM support and stream-owned power.
- `0018-camera-imx615.patch`: IMX615 front sensor driver and Kconfig/Makefile.
- `0019-camera-nord2t-dt.patch`: complete Nord 2T camera DT for IMX355,
  IMX766 and IMX615, pinctrl, supplies/LDOs and SENINF routes.
- `0020-audio-mic.patch`: MT6359 microphone capture wiring/power/quirks and
  48 kHz stereo playback constraint.
- `0021-audio-mic-gain-settle.patch`: 24 dB default microphone PGA gain and
  200 ms DCC capture settle.
- `0022-flashlight.patch`: Nord 2T MT6360 flash LED controller DT and
  standalone V4L2 flash subdev nodes for both flash LEDs (camera flash
  controls; see `docs/flashlight.md`).

Historical progress entries below refer to the earlier patch numbers and names.

## Approved work limits (2026-12-28)

- Only camera bring-up changes: media/V4L2 config, CSI/PHY/seninf/CAMSV/ISP
  patches, sensor drivers/modules, camera DTS, related udev/modprobe/permissions,
  Fedora test packages/tools. Leave CPU/GPU/display/audio/USB/thermal/suspend
  limits and patches untouched.
- Phone writes: only `boot_b` kernel image + normal Fedora package/config
  changes; never `boot_a`, bootloader, `userdata`, calibration/IMEI partitions,
  repartition/format, OTA/stock flash (except known-good `boot_b` restore), or
  relock. Keep a SHA256-verified copy of the current working `nord2t-boot.img`
  before each replacement.
- No direct block-device writes (`dd`) without separate approval; use documented
  flash path. If recovery needs a physical key combo, stop and ask.
- Keep phone charged, watch battery/temperature; no undocumented over-voltage
  or clock rates; don't drive VCM/OIS early.
- Several build → flash `boot_b` → boot → test iterations allowed. Keep the
  newest verified `nord2t-boot.img` on the host for rollback; restore it only if
  the current kernel is unsafe/unbootable or if the user asks. Do not roll back a
  verified working camera kernel just because a work turn/session ended; leave
  the working kernel on `boot_b` while bring-up is active. If the phone is
  unreachable, stop and report.
- If a test needs the phone moved/pointed at a lit scene, stop and ask the user.
- Kernel builds use all cores but run the container at the lowest CPU weight
  (`cpu.weight=1` via `scripts/in-container.sh`). Override with
  `CPU_SHARES=1024` for normal weight or `JOBS=N` to limit parallelism.

## Hardware (from vendor source)

Vendor reference: `OnePlusOSS/android_kernel_oneplus_mt6893` branch
`oneplus/mt6893_14_14.0.0_nord_2t_5g` @ `a5cdca1`, cloned read-only at
`tmp/vendor/kernel` (gitignored). Key files:
`arch/arm64/boot/dts/mediatek/cust_oplus21881_camera.dtsi`,
`oplus6893_21881.dts`, `mt6893.dts`, and
`drivers/misc/mediatek/imgsensor/.../21881`.

| Cam | Role | Sensor (vendor name) | MIPI | I2C addr | MCLK | Reset | EEPROM |
|---|---|---|---|---|---|---|---|
| cam0 | main 50 MP (OIS) | `imx766_mipi_raw21881` | **C-PHY**, 3 lanes | 0x20 | 24 MHz, GPIO150 CMMCLK1 | GPIO144 | i2c2 @ 0x50 |
| cam1 | front 32 MP | `imx615_mipi_raw21881` | D-PHY, 4 lanes | 0x20 | 24 MHz, GPIO149 CMMCLK0 | GPIO143 | i2c4 @ 0x51 |
| cam2 | ultrawide 8 MP | `imx355_mipi_raw21881` | D-PHY, 4 lanes | 0x34 | 24 MHz, GPIO151 CMMCLK2 | GPIO145 | i2c4 @ 0x52 |
| cam4 | mono 2 MP | `gc02m1b_mipi_mono21881` | D-PHY, 1 lane | 0x6e/0x6f | 24 MHz, GPIO136 CMMCLK3 | GPIO130 | i2c4 @ 0x53 |

Power/GPIO notes from `cust_oplus21881_camera.dtsi`:
- common `vcamio` supply = `mt_pmic_vcamio_ldo_reg`;
- camera PMIC `fan53870` chip enable GPIO29;
- cam0: `vcamd` GPIO133 + GPIO186, `vcama` GPIO146, OIS GPIO6, extra power GPIO133;
- cam1: `vcamd`/`vcama` GPIO146;
- cam4: `vcama` GPIO147.
- Vendor uses GPIOs as regulator enables in its own sequence; confirmed from
  `imgsensor_hwcfg_mt6885.c` (`sensor_power_sequence_21881`) and
  `imgsensor_hwcfg_custom.c` (`Oplusimgsensor_power_fan53870_21881`):
  cam0 RST GPIO144, VOIS/ VOIS_1 GPIO6 (OIS, left off for raw bring-up),
  AFVDD = fan53870 LDO6 2.8 V (VCM, left off for raw bring-up), AVDD_1 =
  fan53870 LDO3 2.8 V, AVDD = GPIO146 (1.8 V rail switch), DVDD = GPIO133,
  DVDD_1 = GPIO186, DOVDD = MT6359 `vcamio` 1.8 V, MCLK = GPIO150 CMMCLK1
  (24 MHz), I2C2 = GPIO141/142. Vendor order: RST low -> VOIS -> AFVDD ->
  AVDD_1 -> AVDD -> DVDD/DVDD_1 -> DOVDD -> MCLK -> RST high. OIS/VCM are not
  driven in the initial bring-up.

Focus/VCM findings (2026-12-29, plan Task 1):
- Vendor `libcameracustom.so` `LensList_main` maps IMX766 sensor ID `0xD766`
  to the **AK7377AF** voice-coil driver; vendor kernel `AK7377AF.c` uses I2C
  slave address 0x0C (7-bit) and drives the VCM on the camera I2C bus
  (`i2c2_cam`, currently Linux `i2c-5`/`i2c-camera2`). The lens driver bound
  as `5-000c` and accepted focus commands without I2C warnings (Task 3).
- AK7377 registers: 12-bit position split across reg 0x00 (bits 11:4) and
  reg 0x01 (bits 3:0 in the high nibble); reg 0x02 mode: `0x00` active,
  `0x20` standby. Mainline `ak7375.c` already has the same high/low-byte
  write format (`shift_pos = 4`, 12-bit control); adding an AK7377 chipdef
  needs `mode_standby = 0x20` and a DT node with `vdd-supply = <&fan_ldo6>`
  (AFVDD 2.8 V) plus `vio-supply = <&mt_pmic_vcamio_ldo_reg>`, linked from
  the IMX766 node via `lens-focus`.
- IMX766 module EEPROM at camera I2C bus address 0x50 (read while streaming):
  lens ID `0x0148`, VCM ID `0x00e5`, raw `Dac_mac`/`Dac_inf` bytes
  `0x92..0x95` = `0x0dcb`/`0x01ff`; vendor divides by 4 to get 10-bit
  positions **Dac_mac = 882**, **Dac_inf = 127**, i.e. 12-bit AK7377 control
  positions **3528 (macro)** and **508 (infinity)** (`pos * 4`). Keep
  calibrated clamp `508..3528` in libcamera and use `0` only as the
  powered-down rest position on stream stop. OIS GPIO6 stays off.

VCM bring-up/manual focus proof (2026-12-29, plan Tasks 2–3):
- Reviewer PASS on kernel commits `2972dd1` and `ff8bbb5` (patch 0033:
  AK7377 chipdef/compatible in `ak7375.c`, DT `camera-lens@c` on `i2c2_cam`
  with `vdd-supply = <&fan_ldo6>` and `vio-supply =
  <&mt_pmic_vcamio_ldo_reg>`, IMX766 `lens-focus = <&ak7377>`, MT6893 SENINF
  lens hook wired, `lens_focus` default 508). Only `boot_b` was flashed with
  image `693b9655…` (kernel #29); rollback `89999ce2…` is kept.
- Boot/panel healthy: SSH returned, `bl_power=0`, DSI DPMS `On`; modules
  loaded in the documented order including `ak7375` (probe creates
  `/dev/v4l-subdev3`, `focus_absolute` min 0 max 4095 default 0).
- During streaming, `ak7375` runtime status is `active`, `focus_absolute`
  reads the requested position (508/1000), and regulator state shows
  `cam0-afvdd` enabled (other camera rails enabled only as normal sensor
  rails); after stop it returns to `suspended` and all camera rails
  including `cam0-afvdd` disable. Panel stayed `bl_power=0`, DPMS `On`.
- Sharpness proof at 1920x1080 on the same scene (center Laplacian variance):
  position 508 (inf) = 12.05, 1000 = 25.40, 2000 = 5.84, 3528 (macro) =
  5.75, confirming focus movement and direction (higher position focuses
  closer; scene peak around 1000). Streams ran ~30 fps; IMX355 1280x720 and
  IMX766 4096x3072 regression captures still work; no oops/hangs. Only the
  pre-existing intermittent non-fatal CAMSV `irq error 0x10000` storm was
  seen during regression and frames still flowed.
- Kernel follow-up `0034-camera-vcm-stream-power.patch` (commit `fb2dc9f`,
  reviewer PASS) makes AK7377 use `manual_power`: opening/closing the lens
  subdev (e.g. libcamera `CameraLens::init()`) no longer powers AFVDD, and
  `s_ctrl` caches requests while suspended. MT6893 SENINF still powers the
  lens on stream start and drops it on stop, but default `lens_focus = -1`
  leaves the focus position to the lens subdev. Image `7ed662ad…` (#30) was
  flashed to `boot_b` only; opening `/dev/v4l-subdev3` while stopped keeps
  `cam0-afvdd` off, writing `focus_absolute=1000` while suspended is cached,
  and the next stream resumes at 1000 with AFVDD on only while streaming;
  after stop the lens returns to `suspended` with AFVDD off and the cached
  position is retained. Panel stayed `bl_power=0`, DPMS `On`, no oops.
  Archived image in `tmp/nord2t-work/camera/iter15-vcm-stream/`.

Contrast autofocus (2026-12-30, plan Tasks 4–5):
- `libcamera-simple-ipa.patch` (built by `build-libcamera-ipa.sh`, which
  also installs the rebuilt `/usr/libexec/libcamera/soft_ipa_proxy` worker
  because `soft.mojom` changed) adds:
  - simple-pipeline `CameraLens` discovery, calibrated range clamp
    `508..3528` (from EEPROM), standard controls `AfMode` (default
    `AfModeContinuous`), `AfTrigger`, `AfPause`, `LensPosition` (dioptres
    `0..10` linearly mapped onto `508..3528`), and metadata `LensPosition`,
    `AfState`, `AfPauseState`, `FocusFoM`;
  - a per-frame cheap contrast FoM in `SwStatsCpu` for both GPU and CPU
    debayer: a subsampled central-two-thirds grid of green samples is averaged
    over 2x2 neighbouring blocks to suppress read/shot noise, black level 16
    is subtracted, adjacent horizontal/vertical squared gradients with noise
    floor 1 are summed, normalized by green mean (`valSum * mean`) so
    exposure/gain changes cancel, and scaled by 16 for low-contrast scenes;
  - a software-IPA AF state machine: startup waits for AE to settle (minimum
    6 frames, then 3 frames with <0.5% exposure and <1% gain change, bounded
    at 28 frames), 9-point coarse sweep over `508..3528`, 5-point fine sweep
    around the best coarse position, and 3-frame averaged finalize at the
    best position. Each lens move waits 2 frames for the VCM to settle before
    metering. A focus result is accepted when the finalize average reaches
    the FoM/mean thresholds and is broadly consistent with the best scan
    sample (`avgFoM * 8 >= bestFoM`), tolerating a transient spike during the
    sweep. Continuous AF smooths FoM before declaring blur and rescans on a
    confirmed >50% drop or >40% mean change with cooldown/backoff;
    inconsistent texture/motion failures retry sooner (60–180 frames) while
    dark/low-contrast scenes back off to 120–300 frames. Manual/auto/
    continuous modes, pause/trigger state and `LensPosition` metadata/clamping
    are exposed; scan start/result lines log at Info (focused/failed position,
    FoM, mean, best FoM).
- Verified via `cam` on IMX766 1920x1080 (current scene, v3 metric
  `126a184`/`8b33f6f`/`7a39455`/`d9f252d`): manual FoM at 0/2.5/5/10 D is
  12/7/3/1; default continuous AF focuses at DAC 696 (`0.62 D`) with FoM 17
  in ~37 preview frames (~1.2 s at 30 fps) and stays stable; the scan and
  finalize measurements agree (FoM 17/best 17). Earlier near/far CLI checks
  (v2 calibrated metric) focused far at 0 D in ~38 frames (~1.3 s), near at
  3.745 D (DAC 1639) in ~42 frames (~1.4 s), and a covered/low-light scene
  failed after ~41 frames and stayed Failed for the rest of a 120-frame
  capture without hunting. Scripted `AfModeManual` + `LensPosition` moves the
  lens exactly; auto+`AfTriggerStart`, `AfTriggerCancel`, and pause/resume
  transitions work. 1080p stays at 30.01 fps; `cam` uses ~117% CPU (one core
  plus helper threads) and the soft IPA worker ~0.3–1.2%; the v3 2x2 grid
  smoothing is the same subsampled metering pass and adds negligible cost.
- Interactive Snapshot/PipeWire test (WirePlumber restart loads the rebuilt
  IPA): user switched between the ultrawide and main cameras, moved between
  near/far scenes and covered/uncovered the lens; preview refocused in a
  bounded time and recovered after transient failed scans. WirePlumber logs
  show v3 metering, scan start and focused/failed results; final state after
  closing Snapshot was lens `suspended`, `cam0-afvdd` disabled, panel
  `bl_power=0`, DPMS `On`, no new oops.
- Reliability update (central two-thirds / x16 metric / 2-frame VCM settle /
  tolerant finalize consistency): `cam -c 2` focused in ~1.5 s at DAC 886
  (`1.25 D`, FoM 83/83) and the PipeWire main-camera path
  (`libcamera_input._base_i2c-camera2_sensor_10`, the one Snapshot uses)
  focused at DAC 886 (`1.25 D`, FoM 87/88) with 4 dropped buffers over 261
  frames in a 10 s 1920x1080 capture. `camera_sensor_10` is the IMX615 front
  camera (no lens/AF), not the main camera.
- Regression: IMX355 1280x720 60 fps capture still works and exposes no AF
  controls; IMX766 4096x3072 capture still saves a 4092x3072 raw/processed
  still. With the scene fully dark (idle screen/lens dark) the 4096x3072
  auto-AF path reports `AfStateFailed` (FoM 0–2, mean 16) instead of moving
  the lens to a false focus; on a lit scene the same path previously
  auto-focused in the bounded scan. AFVDD remains off on stop and OIS GPIO6
  remains untouched.
- Known limitations: contrast AF only (no PDAF); dioptre mapping is linear
  between the EEPROM endpoints (no per-unit curvature calibration); metering
  uses only the central half-frame ROI; very dark/textureless scenes fail
  rather than focus; fast panning during a scan can cause a short Failed
  state and a transient 1–2 s retry (bounded, no hunting); interactive
  Snapshot still-photo retest with the final metric build was not repeated
  (Snapshot still capture path is unchanged and previously verified).

`mt6893.dts` vendor nodes show the blocks: `seninf1..seninf8` (0x1a004000
base), `seninf_top`, `camsys_main/rawa/rawb/rawc` syscons, `camsys@1a000000`,
`kd_camera_hw1`, and `mipi_rx_ana_csi0/1` (0x10217000/0x10218000). MT6893 has
CAMSV0-3 pass1-done events and ISP6-series `cameraisp` blocks.

## Current mainline gaps (Linux 7.3.3 tree)

- `CONFIG_MEDIA_SUPPORT` is **not set**; no V4L2/media-controller stack built.
- No MediaTek `seninf`/CAMSV/ISP driver in `drivers/media/platform/mediatek/`
  (only jpeg/mdp/vcodec/vpu). Mainline has `drivers/phy/mediatek/phy-mtk-mipi-csi-0-5.c`
  but the MT6893 DTS has no camera PHY/CSI/seninf/CAMSV nodes.
- Sensor drivers: mainline has `imx355`; local drivers now exist for `imx766`
  and `imx615`, while `gc02m1` is still missing (plus tuning for the local
  sensors). `libcamera` has no upstream entries for these sensors; the local
  patches add IMX355/IMX766/IMX615 helpers and properties.
- Mainline MT8365 ISP3.0 seninf/CAMSV work exists; the community
  `vpavlin/mt8183-camera` (cloned at `tmp/vendor/mt8183-camera`) proves the
  raw path `sensor → CSI-2 PHY → seninf → CAMSV → DMA → libcamera soft-ISP`
  on MT8183. MT6893 is a newer/different ISP block, so this is a reference,
  not a drop-in driver.

## Plan / milestones

0. **Inventory and safe prep** (in progress): vendor DTS/sensor/register mapping;
   prepare camera doc, build limits, packages (`v4l-utils`, `libcamera` tools).
1. **Power + I2C probe:** add the camera rails/pinctrl/DTS and a way to power and
   identify one sensor (prefer `imx355` cam2: mainline driver exists; or cam0
   after checking `fan53870`). Verify regulator values against vendor source;
   probe sensor ID with existing i2c tools before enabling any CSI streaming.
2. **RAW CSI pipeline:** port/adapt `seninf` + `CAMSV` (or equivalent MT6893 raw
   path) plus PHY/clocks/power domains; enable media config; build as modules;
   add camera DT nodes; capture test-pattern/raw Bayer frames with `v4l2-ctl`.
3. **Sensor driver + libcamera:** get `imx355` (mainline) streaming first, then
   add/port `imx766`/`imx615`/`gc02m1` as needed; wire libcamera simple pipeline
   + software/GPU ISP, PipeWire camera portal; verify with a normal camera app.
4. **Second sensor(s) / tuning / keep in fresh install** once stable.

## Camera cleanup (patch 0019)

The iter6 bring-up pipeline is cleaned up in `0019-camera-cleanup.patch` without
changing the verified IMX355 path:

- Removed the obsolete `nord2t_cam_probe` module (source, build/package loop)
  and the disabled `camera_probe` DT node/pinctrl group. `camera_fan_pins`
  (GPIO29) and `imx355_pins` (GPIO145 reset + GPIO151 CMMCLK2) remain.
- MT6893 SENINF routing and D-PHY timing are per-endpoint DT properties on
  `seninf_in0_ep` instead of module parameters:
  `mediatek,csi-port = <1>`, `mediatek,seninf-mux = <0>`,
  `mediatek,cam-mux = <3>`, `mediatek,pixel-mode = <0>`,
  `mediatek,settle-delay = <0x10>`, `mediatek,hs-trail = <0x34>`.
  The MT6893 routing module parameters are removed; missing/invalid properties
  fail SENINF probe. Later cameras get their own endpoint values.
- `nord2t_fan53870` uses an LDO description table (`ldo4` 2.8 V enable bit 3,
  `ldo2` 1.2 V enable bit 1); unknown DT children are ignored. GPIO29 is still
  requested `GPIOD_OUT_HIGH` and never lowered; only camera LDO enable bits are
  read-modify-written.
- `mtk-camsv`: added `.owner = THIS_MODULE`; `start_streaming` failure paths
  and `stop_streaming` now disable the hardware, mask/ack CAMSV interrupts and
  `synchronize_irq()` before completing buffers, freeing the scratch DMA buffer
  or dropping runtime PM. Bring-up override knobs were removed. Final patch
  0020 adds `out_mode=3` auto (2 on MT6893, 0 elsewhere), and MT6893 16-bit
  output uses `MODULE_EN.PAK_EN|PAK_SEL=1` with `PAK=0`; explicit `out_mode`
  0/1/2 remain available.
- MT6893 mode-0/1 PAK mapping remains `8=RAW8, 9=RAW10, 10=RAW12, 11=RAW14`
  (table's reversed mapping +8).

Deferred to later passes: migrating the camera I2C bus from `i2c-gpio` to
hardware `i2c-mt65xx`, proper SMI/IOMMU integration instead of the LARB14
non-MMU register write, full topckgen/camsys clock-driver consolidation,
libcamera simple pipeline + software ISP + PipeWire, and the other sensors.

## Userspace stack (libcamera + PipeWire)

Kernel image `4415538e…` (patches 0001–0019 plus `CONFIG_UDMABUF=y`) is the
verified raw + libcamera/PipeWire kernel. Required userspace pieces:

- **libcamera simple pipeline with software ISP:** Fedora libcamera 0.7.2
  disables the software ISP for `mtk-seninf` by default. Config
  `device/rootfs/etc/libcamera/configuration.yaml` sets
  `pipelines: simple: supported_devices: [{ driver: mtk-seninf, software_isp: true }]`.
  libcamera then exposes processed sRGB streams (ABGR8888/XBGR8888/…) via
  `ipa_soft_simple` and GPU EGL debayer (Mali-G77). Default configuration uses
  `software_isp.mode: gpu` (CPU debayer fallback remains available with
  `mode: cpu`).
- **dma-buf provider:** `CONFIG_UDMABUF=y` in `kernel/config` creates
  `/dev/udmabuf`; the udev rule `60-nord2t-camera.rules` puts it in `video`
  group (`0660`) and `device/install-fedora.sh` puts user `neo` in `video`
  together with `media0`/`video0`/`v4l-subdev*`.
- **Sensor helpers and static properties:** Fedora's libcamera 0.7.2 has no
  IMX355, IMX766 or IMX615 entry in `libipa`, so AE cannot convert V4L2
  analogue-gain codes to real gain. `libcamera-sensors.patch` combines the
  helper and static-property changes for all three sensors: IMX355's linear
  `1024/(1024-code)` helper (gain 1–16x, matching mainline `imx355.c`),
  IMX766's linear `16384/(16384-code)` helper (gain 1–64x, matching register
  0x0204), and IMX615's linear `code/64` helper (vendor gain units 64..4096
  mapped to register 0x0204) — all with black level 64. AE ramps exposure
  then analogue gain. The patch also adds the properties (IMX355 1.12 µm,
  IMX766 1.0 µm, IMX615 0.8 µm, test-pattern maps, delays), back-camera
  location for the rear sensors and front-camera location for IMX615.
- **Mounting orientation:** the mainline drivers expose neither
  `V4L2_CID_CAMERA_ORIENTATION` nor `V4L2_CID_CAMERA_SENSOR_ROTATION`, so the
  sensor patches set the Nord 2T orientation defaults (90° rear; 90° front
  after the vendor 270° value rendered upside down on this handset). The
  phone is normally used lying on its **left side horizontally**; relative to
  the raw sensor view that needs a **90° clockwise rotation** from the
  upside-down 180° book view (not a mirror). Because a 90° rotation is a
  transpose the sensor's H/V flip registers cannot perform, the simple
  pipeline leaves the sensor flips off and reports `Orientation::Rotate90`;
  PipeWire sets `SPA_META_TRANSFORMATION_270` and `pipewiresrc` posts the
  GStreamer `image-orientation=rotate-270` tag. Raw scene comparison confirmed
  the IMX766 uses the same mounting orientation as IMX355; the IMX615 front
  camera reports 90° after 270° showed upside down in Snapshot. Snapshot's
  viewfinder honors the tag and intentionally mirrors the front preview; `cam`
  writes the raw stream buffer and does not apply orientation metadata itself.
- **MT6893 SENINF route selection:** `libcamera-mtk-pipeline.patch`
  extends the simple pipeline to select each sensor's subdev internal route
  (sink pad → capture source pad) in both TRY and ACTIVE state before format
  negotiation, and in `configure()` (not `start()`, because setting the
  routing table resets SENINF stream formats). This lets libcamera choose
  IMX355 pad 0, IMX766 pad 1 or IMX615 pad 2 on the shared CAMSV0 output.
- **Mid-stream stop / camera switch:** the stop fixes in
  `libcamera-mtk-pipeline.patch` combine both changes.
  `SimpleCameraData::clearIncompleteRequests()`
  cancel requests already handed to SoftISP or waiting for IPA metadata
  (tracked in `frameInfo_`), not only those still in `conversionQueue_`, and
  disconnects the simple pipeline's V4L2 `bufferReady` handler before stopping
  SoftISP/video. Without them, stopping mid-frame left pending requests in
  `PipelineHandler::queuedRequests_` (aborting `stop()` with an assertion when
  switching cameras), and buffers returned during `streamOff()` could queue a
  `Debayer::process` for a conversion buffer about to be freed (crashing on
  next stream start). Logs still show a non-fatal `FCQueue ... Obtained an
  uninitialised FrameContext` warning at stop. Verified interrupted `cam` and
  PipeWire captures on both sensors stop cleanly, including three consecutive
  1920x1080 WirePlumber capture restarts on both GPU and CPU paths.
- **Low-light 30 fps startup:** `libcamera-mtk-pipeline.patch` computes the
  30 fps VBLANK in the simple pipeline and applies it to the sensor before
  `streamOn()`, so sensors whose preview mode defaults to 60 fps (IMX355
  1924x1080, FLL 1306) start directly at 30 fps (FLL 2612) instead of sending a
  short 60 fps burst and switching rates mid-stream. That startup transition
  caused irregular/old frames on the first wide-angle PipeWire/Snapshot open;
  verified with `cam -c 3` (33.3 ms from frame 0) and `pipewiresrc` 1920x1080
  (steady 33.3 ms, no initial offset gaps).
- **Tuning files:** `device/rootfs/usr/share/libcamera/ipa/simple/imx355.yaml`,
  `imx766.yaml` and `imx615.yaml` enable the proper black level and
  AWB/AGC/Adjust. IMX766 and IMX615 currently reuse the IMX355 CCM matrices
  provisionally until their own matrices are calibrated under a lit scene. On the current 10-bit
  CAMSV path (`out_mode=3` -> 2 on MT6893), the kernel writes the 10-bit sensor
  sample left-aligned in 16-bit little-endian words (`V << 4`, bits 13:4).
  `libcamera-mtk-pipeline.patch` converts unpacked `*10` input to 8-bit with
  `>> 6` (i.e. `V >> 2`), so the IMX355 10-bit black pedestal 64 maps to 16 in
  8-bit pixels. Tuning `blackLevel` is therefore `4096` (16 << 8). The old
  RAW8 path appeared as 64 in 8-bit (`blackLevel: 16384`) and is kept only as
  `out_mode=0` fallback. The upstream IMX355 CCMs (2920/3630/4550/5580 K) are
  enabled again now that the true 10-bit path and denoise v8 are working; they
  were previously disabled on the noisy pre-denoise path because they clipped
  channels/amplified chroma speckle. Live `ccm_strength`/`saturation` overrides
  let us re-tune them quickly without rebuilding.
- **libcamera RAW10 conversion:** `libcamera-mtk-pipeline.patch` also converts
  the unpacked 16-bit left-aligned `*10` formats (`SBGGR10/SGBRG10/SGRBG10/
  SRGGB10`) to 8-bit rows for CPU debayer/stats, while retaining MediaTek
  LSB-first packed `*10_CSI2P` conversion for `out_mode=1`. This path is
  sensor-agnostic and handles IMX355, IMX766 and IMX615.
- **MT6893 10-bit GPU debayer + denoise:** `libcamera-mtk-gpu-debayer.patch`
  extends `DebayerEGL` for the same left-aligned 16-bit `*10` input. The input
  is exposed as a two-channel 8-bit texture (`GL_RG` /
  `DRM_FORMAT_RG88`, with the mapped-texture upload fallback used on Panfrost
  because its EGL import rejects RG88 DMABUF) and `bayer_unpacked.frag` decodes
  `(low + high*256) / 16384` = `V / 1024`, matching the CPU path's
  `(V >> 2) / 256` scale and tuning black level. `SwStatsCpu` learns the
  left-aligned 10-bit layout (`raw16 >> 6`) for GPU-mode statistics. A second
  GPU pass implements the same edge-preserving 4-neighbour luma-threshold
  denoise as `DebayerCpu` (`denoise_threshold`/`denoise_strength`). The live
  `/run/nord2t/camera-tune.conf` parser and `applyTuneOverrides()` moved into
  the shared `Debayer` base class so CPU and GPU apply identical gamma/
  contrast/saturation/CCM/black-level/AWB overrides. On the phone at 1920x1080
  (IMX766 2048x1152 input) GPU debayer measured `16.2 ms/frame` and 34.1%
  WirePlumber CPU versus `32.7 ms/frame` and 379.5% CPU for the CPU path;
  captured mean RGB/percentiles and noise match closely (GPU lap-std 1.22 vs
  CPU 0.94, denoise enabled). CPU fallback (`mode: cpu`) and camera stop/switch
  were also re-verified.
  - Fixed two pink/violet vertical lines on the main camera in Snapshot
    (2026-12-29), folded into `libcamera-mtk-gpu-debayer.patch`: it
    snaps GPU sampler coordinates to exact input texel centres and uses exact
    texel steps. With 2048x1152 -> 1920x1080 scaling, output rows 224 and 704
    landed exactly/nearly on input texel boundaries; GL_NEAREST tie-breaking
    picked the neighbouring raw row while the shader's `floor()` parity used
    the other row, giving two full rows of wrong Bayer colour (vertical lines
    after the 90-degree orientation tag). Verified with IMX766 colour-bar test
    pattern and real frames: those row anomalies are gone and GPU test-pattern
    mean matches CPU debayer (`154/166/134` vs `159/171/137`).
- **Nord 2T GPU ISP library:** `device/rootfs/usr/local/lib/nord2t/nord2t-isp.cpp`
  builds as the standalone `/usr/local/lib/nord2t/libnord2t-isp.so` (GLES2/EGL
  only) and is loaded by the optional `dlopen` hook in
  `libcamera-mtk-gpu-debayer.patch` (`DebayerEGL`). After the debayer pass the library renders the final image on
  the same EGL context in two GPU passes: a wide separable luma-guided chroma
  denoise (radius-6 horizontal pass into a private temporary FBO, then
  radius-6 vertical pass) and an edge-preserving 5x5 luma denoise (both
  noise-adaptive from the AGC analogue gain passed in `DebayerParams`), with
  thresholded unsharp sharpening on real edges (boost limited to +-24 luma
  levels to suppress halos), optional soft highlight compression (`isp_tone`,
  applied to luminance and scaled across RGB so hue/white balance are
  preserved instead of shifting highlights yellow) and radial lens-shading
  compensation (`isp_lens_shading`, default off pending calibration). A
  multi-frame temporal pass was prototyped and removed: the simple ±1 px
  blend produced ghosting on real movement and is not worth carrying in its
  current form; the ISP is single-frame only. If the library is absent,
  `isp_enable=0`, or it fails, libcamera falls back to the built-in GPU
  denoise pass; CPU mode is unchanged. To compare ISP changes on exactly the
  same input, `tools/isp-local/run.sh` (`render.cpp` + `shaders/`) runs
  libcamera's first pass, the built-in denoise pass and `libnord2t-isp.so` on
  one raw frame, applying the live tune overrides and the phone's per-frame
  clipping-aware grey-world AWB + CCT-interpolated IMX766 CCM (generates
  `compare.html` and noise/edge metrics; see `tools/isp-local/README.md`).
  On 2026-12-30 the wide-chroma two-pass ISP was measured on the bright-room
  raw: matched flat patches (door/wall/ceiling) kept luma high-pass std
  `~1.9-2.4` while chroma high-pass std dropped from `~2.4-2.6` (old single
  5x5 ISP) to `~0.5` (reference JPEG `~0.1-0.2`); full-frame metrics on the
  same raw were chroma `3.23` (built-in) / `1.80` (undenoised first pass) ->
  `0.46` (wide-chroma ISP), edge gradient `33.15` -> `35.37`, mean `139.6`,
  clip `0.89%`. With the luma-preserving `isp_tone=1.0`, room-scene luma p90
  dropped `220.5` -> `202.3` and p99 `248.4` -> `238.3` (reference `190.1` /
  `219.2`) with white chromaticity unchanged (`R/G 0.980`, `B/G 0.974`) and
  clip `0.88%` -> `0.46%`; tabletop clip dropped `17.96%` -> `9.77%`.
  Raising `isp_sharpen` to `0.80` lifted the edge metric `35.82` -> `36.10`
  with tone on, without increasing measured noise. IMX766 1920x1080 still
  runs at 30.01 fps and full-res 4092x3072 still captures normally (`10`
  frames in `3.8 s`, ~4.3-5 fps).
  Reference tuning against two matched reference photos (tabletop and bright
  room) uses the average colour of bright neutral pixels ("average white").
  The room reference's average white is R/G `0.992`, B/G `0.951`; the default
  pipeline rendered `1.003`, `1.019` (magenta cast), while the tabletop
  rendered `0.963`, `0.973` vs reference `1.002`, `0.955`. Matching the
  average white across both scenes gives `awb_r_scale=1.01`,
  `awb_b_scale=0.95` (room `1.006`, `0.952`; tabletop `0.961`, `0.938`).
  A stronger blue reduction (`awb_b_scale=0.94`) plus per-channel
  `isp_tone=1.0` matched the room white numerically but looked too
  yellow/creamy; `isp_tone` now scales luminance proportionally instead, and
  is enabled with `isp_sharpen=0.80`. The tabletop's residual green cast is
  left to the AWB/CCM
  (the provisional IMX355 CCM renders warm/green surfaces less saturated and
  blue surfaces more saturated than the reference; proper calibration needs a
  colour chart). Flat-wall chroma noise was much higher than the reference
  JPEG (`~1.8-2.5` vs `~0.1-0.2` 8-bit Cb/Cr high-pass std); the wide-chroma
  ISP pass now brings it down to `~0.5`.
  `libcamera-simple-ipa.patch` adds
  clipping-aware grey-world AWB (unclipped colour sums/counts in `SwIspStats`
  with fallback when too few samples) and temporal gain smoothing (bounded
  per-update steps, gains clamped 0.25..4) so bright/coloured scenes do not
  cause white-balance jumps.
- **Patched build script:** `build-libcamera-ipa.sh` builds both the patched
  `ipa_soft_simple.so` and the patched `libcamera.so.0.7.2` from the same
  libcamera 0.7.2 source tree, stages them via Meson (so the build-tree RUNPATH
  is stripped), and installs them over Fedora's files; it also compiles
  `libnord2t-isp.so` from `nord2t-isp.cpp` (set `LIBCAMERA_TARBALL` to use a
  local tarball offline). Originals (including `libcamera.so.0.7.2`) are
  backed up in `/usr/local/lib/nord2t/libcamera-orig/`. The unsigned module
  runs in libcamera's isolated `soft_ipa_proxy` worker, which works normally.
- **PipeWire:** `pipewire-plugin-libcamera` provides the libcamera SPA plugin.
  WirePlumber normally gates the camera monitor on an active logind seat;
  because the phone boots headless (GDM disabled), config
  `device/rootfs/etc/wireplumber/wireplumber.conf.d/50-nord2t-camera.conf`
  disables only `monitor.camera.seat-monitoring` so the camera is always
  exposed.

Verified commands (as user `neo`, after `systemctl --user start pipewire
wireplumber`; user must have `video` group from a fresh login/reboot):

```sh
# libcamera CLI with software ISP. With all three sensors cam -l reports:
#   1: Internal front camera (/base/i2c-camera/sensor@10)  (imx615)
#   2: Internal back camera (/base/i2c-camera2/sensor@10)  (imx766)
#   3: Internal back camera (/base/i2c-camera/sensor@1a)   (imx355)
# cam writes the raw stream buffer (sensor orientation); PipeWire/Snapshot
# clients apply the orientation tag. In a dim scene AE needs several hundred
# frames (~300 at 30 fps) to ramp exposure/gain; short captures look dark.
cam -c 2 -C300 -s role=viewfinder,width=1280,height=720 --file=/tmp/cam766.ppm
cam -c 3 -C300 -s role=viewfinder,width=1280,height=720 --file=/tmp/cam355.ppm
cam -c 1 -C60 -s role=viewfinder,width=1280,height=720 --file=/tmp/cam615.ppm

# PipeWire camera nodes and capture via GStreamer
wpctl status   # Video -> Devices: imx615/imx766/imx355 [libcamera]; one Front + two Back sources
# imx615 node:
#   target-object=libcamera_input._base_i2c-camera_sensor_10
# imx766 node:
#   target-object=libcamera_input._base_i2c-camera2_sensor_10
# imx355 node:
#   target-object=libcamera_input._base_i2c-camera_sensor_1a
gst-launch-1.0 -q pipewiresrc target-object=libcamera_input._base_i2c-camera_sensor_1a \
  num-buffers=1 ! video/x-raw,width=1280,height=720 \
  ! videoflip video-direction=auto \
  ! videoconvert ! videoscale ! video/x-raw,format=RGB,width=720,height=1280 \
  ! pngenc snapshot=true ! filesink location=/tmp/pw.png

# Native fullscreen preview (auto-rotates from the orientation tag; portrait
# stream fills the phone screen, which is landscape when lying on its left side)
gst-launch-1.0 -q pipewiresrc target-object=libcamera_input._base_i2c-camera_sensor_1a \
  ! video/x-raw,width=1280,height=720 ! videoflip video-direction=auto \
  ! videoconvert ! videoscale ! video/x-raw,width=1080,height=1920 \
  ! waylandsink fullscreen=true
```

Request `1280x720` from `pipewiresrc` explicitly (or request the desired size
in caps): the PipeWire libcamera plugin otherwise picks the advertised size
closest to 640x480, and scaling 640x480 to 1080x608 distorts the aspect ratio.
`videoflip video-direction=auto` follows the `image-orientation` tag;
Snapshot's viewfinder handles the tag automatically. The sensor's default
simple-pipeline mode is a 1924x1080 16:9 crop; after the 90° rotation the
stream is portrait 1080x1920.

### Capture helper (over SSH)

`scripts/phone-capture.sh` captures camera frames from the phone (bringing up
`scripts/usb-net.sh` only if needed). Processed captures use libcamera `cam`
and therefore exercise the GPU ISP; raw captures configure the IMX766 V4L2
pipeline directly and write consecutive sensor frames (16-bit LE, left-aligned
10-bit, stride 8192 at 4096x3072) that `tools/isp-local/run.sh` accepts:

```sh
# Processed main-camera full-res frame through libcamera/GPU ISP -> tmp/phone-capture.png
# (requests 4096x3072, libcamera debayer output is 4092x3072, 120 frames AE settle)
scripts/phone-capture.sh processed
# Consecutive processed full-res frames (GPU ISP) -> frame-*.png
scripts/phone-capture.sh processed --sequence -n 8 -o tmp/seq
scripts/phone-capture.sh processed --sequence --format ppm -n 8 -o tmp/seq-ppm
# Raw main-camera full-res frames (4096x3072, 8 frames after 2 skipped) -> tmp/phone-capture.raw
# Settles 1080p preview AE + contrast AF, then applies the settled exposure/gain
# and focus position to the raw V4L2 capture (realistic scene-dependent controls)
scripts/phone-capture.sh raw
# Explicit manual exposure controls (both -e and -g required; skips AE/AF preview)
scripts/phone-capture.sh raw -e 1500 -g 14336 -o tmp/manual.raw
# Feed captured raw frames straight into the same-frame GPU ISP harness
tools/isp-local/run.sh tmp/phone-capture.raw 0 \
  device/rootfs/etc/nord2t/camera-tune.conf /tmp/opencode/isp-local/out
```

Both modes default to the main camera's full sensor resolution: processed
`4096x3072` requested (`4092x3072` debayer output) and raw `4096x3072`.
Raw V4L2 capture bypasses libcamera AE/AF, so by default the helper first
runs a 1920x1080 libcamera preview (`cam --metadata`) for `--ae-frames`
(default 60) frames. At 30 fps this settles AE and contrast AF in ~3 s
instead of running full-res AE/AF at 4-6 fps. It reads the settled sensor
`exposure` and `analogue_gain` plus the lens `focus_absolute`, scales the
exposure to the raw sensor mode's line time (1920x1080 preview uses the
2048x1152 sensor mode ~6.78 us/line; raw 4096x3072 uses ~10.36 us/line), and
applies exposure/gain/focus to the raw V4L2 capture. This avoids stale AE
state, fixed-exposure assumptions and full-res AF failures leaving the lens
at ~0.8 m. Use `-e` and `-g` together for explicit manual exposure controls;
one alone is rejected. IMX766 gain codes map as `16384/(16384-code)` (0=1x,
14336=8x, 16128=64x). Verified on-phone: 1080p preview focused at
`focus_absolute=508` (infinity), `AfState=2`, `FocusFoM=28` with
`exposure=3428`, `gain=15041`; raw full-res capture uses the scaled exposure
and same gain/focus. Increase `--ae-frames` in dim scenes if AE/AF has not
settled.
Processed `cam` captures use libcamera AE with the normal uncapped behavior by
default (`ae_max_exposure_us=0`). The optional live key
`ae_max_exposure_us` can cap exposure time in microseconds: for example
`16667` (~1/60 s) moves excess dim-scene exposure into analogue gain to reduce
motion blur at the cost of more noise. Verified on-phone with the cap enabled:
1280x720 metadata settled at `ExposureTime=16665` us with
`AnalogueGain=19.9x` at `16667`, and `8329` us / `50.4x` at `8333`; full-res
4092x3072 processed capture still works.

The live AE key `ae_target_msv` (default 2.5, upstream simple-IPA histogram
target) lowers the exposure target to keep more highlight headroom; the shipped
`camera-tune.conf` uses `ae_target_msv=2.2`. On a 1080p test scene with a bright
floor reflection, the upstream target clipped `3.00%` (luma >= 240 `4.47%`,
mean `155.2`), while `ae_target_msv=2.1` gave clip `0.57%` (luma >= 240 `1.80%`,
mean `135.6`). A dynamic highlight-fraction guard was tried and removed because
it could fight the mean target and oscillate with the delayed sensor controls;
the single lower target converges without feedback loops.
Full resolution is the primary image-quality test target; `-s 1920x1080` is
only a faster preview/video-resolution check. Full-res processed capture runs
at ~4-6 fps with the GPU ISP (versus 30 fps at 1080p), so a
default 120-frame single capture takes ~30 s including camera startup, and an
8-frame full-res PNG sequence takes ~19 s (streaming plus transferring ~300 MB
of PPMs and converting 12 MP frames in parallel locally). Use `--format ppm`
to skip PNG conversion when inspecting locally.

`processed --sequence` saves every frame `cam` captures
(`frame-000000.png`, `frame-000001.png`, ...) so a consecutive processed
stream can be inspected locally. It
captures `-n` frames starting from stream start (default 8), and replaces
previous `frame-*.png`/`frame-*.ppm` files in the output directory. For the
main camera (camera 2), both `processed` and `raw` first settle AE and
contrast AF on a 1920x1080 preview stream for `--ae-frames` (default 60),
then seed the target sensor exposure/gain (scaling exposure lines from the
preview 2048x1152 mode to full-res 4096x3072 when needed). `processed` also
passes the preview lens position to the target stream via an `AfModeManual`
capture script, preventing slow full-res AF scans from wandering through
focus positions during short sequences. Verified on-phone: preview reported
`focus=508` (infinity), `AfState=2`, `FocusFoM=29`, and full-res raw capture
used `exposure=2275` / `gain=15041` / `focus=508` in ~10 s; a full-res
processed 4-frame sequence used `exposure=1818` / `gain=15041` / `focus=508`
and was noticeably sharper than the previous full-res sequence. Use
`-c 1` for the IMX615 front camera or `-c 3` for the IMX355 ultrawide (these
skip the main-camera preview seeding); raw mode is IMX766-only for now.

### Live camera tuning (no rebuild / no camera restart)

`libcamera-mtk-pipeline.patch` makes the CPU software ISP reload overrides from
`/run/nord2t/camera-tune.conf` every frame. The helper script validates a
user-editable config and atomically writes that runtime file:

```sh
nano ~/.config/nord2t/camera-tune.conf   # seeded from /etc/nord2t/camera-tune.conf
nord2t-cam-tune update                   # validate + apply live
nord2t-cam-tune show                     # show active config + runtime state
nord2t-cam-tune reset                    # clear overrides -> sensor/tuning defaults
```

Changes apply while Snapshot/PipeWire/`cam` is streaming (usually within a
frame or two). Supported keys (all optional; comment out to return to the
sensor/tuning-file default): `gamma` (0.1..10), `contrast` (0..2),
`saturation` (0..2), `ccm_strength` (0..1 blend of tuning CCM toward identity),
`ccm` (3x3 row-major), `blacklevel` (0..255), `denoise_threshold` (0..255),
`denoise_strength` (0..1; 0 skips the built-in denoise pass; also scales the
GPU ISP denoise when `isp_denoise_luma`/`isp_denoise_chroma` are absent),
`awb_r_scale`/`awb_b_scale` (0.25..4 multipliers on automatic gains).
The standalone GPU ISP library reads the same file and adds:
`isp_enable` (0 falls back to libcamera's built-in GPU denoise pass),
`isp_denoise_luma` / `isp_denoise_chroma` (0..1 blend strengths),
`isp_denoise_range` (2..128 luma range threshold), `isp_sharpen` (0..1.5),
`isp_sharpen_threshold` (0..64 dead-zone), `isp_tone` (0..1 soft highlight
compression), `isp_lens_shading` (0..1 radial compensation),
`isp_gain_adaptive` (0..1 gain-dependent denoise scaling),
`ae_max_exposure_us` (0..1000000; optional AE exposure-time cap in
microseconds, 0 disables, default 0) and `ae_target_msv` (1.0..4.5; AE
histogram target, default 2.5; live-reloaded by the simple IPA). The mechanism
is sensor-agnostic and can be reused for the other cameras.

### Optional per-unit IMX766 QSC calibration

IMX766 is a Quad Bayer sensor and each module has per-unit Quad Bayer Coding
Sensitivity Correction (QSC) data in its EEPROM: 3072 bytes at `0x1e30`,
written by the vendor to sensor registers `0xc800..0xd3ff`. This data is not
part of the repo or compiled modules. `0016-camera-imx766.patch` makes the
driver load it optionally from `/usr/lib/firmware/nord2t/imx766-qsc.bin` at
stream start, validate the size, write the table, and enable QSC with
`0x32d2`; if the file is absent or invalid, the driver explicitly clears
`0x32d2` (QSC off) and otherwise uses the same stream path as before. Loading
on each stream start allows A/B comparison without a module reload or reboot.

`nord2t-camera-qsc` manages the per-phone file:

```sh
sudo nord2t-camera-qsc status
sudo nord2t-camera-qsc install                    # extract from phone's persist partition
sudo nord2t-camera-qsc install /path/to/rear_camera_eeprom_data.bin
sudo nord2t-camera-qsc install /path/to/persist.img
sudo nord2t-camera-qsc off                        # disable for next stream
sudo nord2t-camera-qsc on                         # re-enable for next stream
```

`install` extracts only the 3072-byte QSC table (not the full EEPROM/SN),
writes it as `root:root` mode 0644 to
`/usr/lib/firmware/nord2t/imx766-qsc.bin`, and validates the 32768-byte
EEPROM layout, QSC version byte and QSC region. The default source is
`/dev/disk/by-partlabel/persist` (read with `debugfs`, read-only);
`device/install-fedora.sh` runs this automatically on the phone when the
persist partition is available, but failure is non-fatal. `off`/`on` rename
the file to `.disabled` and back; close and reopen the camera stream
(Snapshot/`cam`) to apply. `dmesg` logs `QSC calibration enabled from
nord2t/imx766-qsc.bin` or `QSC calibration disabled: <reason>` (for example
`firmware not found`, `invalid firmware size`, `firmware load failed` or
`firmware write failed`) when the state changes. A failed QSC table write
fails that stream start and still clears `0x32d2` before returning.

QSC is sensor sensitivity calibration, not color CCM/AWB calibration; it does
not replace per-unit color calibration.

Known non-blocking warnings: the mainline `imx355` driver still lacks the
recommended V4L2 camera orientation control `0x009a0922` (libcamera warns, but
the patched properties/rotation defaults above handle orientation/location).
Full-resolution captures with IMX766 4096x3072 can occasionally log a
non-fatal `mtk-camsv ... irq error 0x20000` (IMGO overrun; frames are still
delivered). `mtk-camsv` also appears as a V4L2 device in PipeWire alongside
the libcamera source. The IMX355/IMX766 SoftISP uses the 16-bit left-aligned
path with GPU denoise; in dim scenes AE ramps slowly (dark first frames) and
analogue gain reaches 16x/64x.

### Full-resolution stills

The kernel uses `CONFIG_ARCH_FORCE_MAX_ORDER=13` (32 MiB contiguous, order 13
on 4K pages) so CAMSV `vb2_dma_contig` can allocate the IMX766 4096x3072
16-bit buffer (25,165,824 bytes) and IMX355 3280x2464 buffer (16,163,840
bytes). `CLK_TOP_CAM_SEL` is parented to `UNIVPLL_D4` (624 MHz, vendor
`cam_step` 2) because the 798.17 MHz C-PHY link needs a 478.9 MHz SENINF pixel
clock; 416 MHz gives a negative clock divider and CAMSV TG/IMGO errors. Raw
full-res IMX766 capture:

```sh
media-ctl -d /dev/media0 -R '"1a004000.seninf" [1/0 -> 4/0 [1]]'
media-ctl -V '"imx766 5-0010":0 [fmt:SRGGB10_1X10/4096x3072]'
media-ctl -V '"1a004000.seninf":1 [fmt:SRGGB10_1X10/4096x3072]'
media-ctl -V '"1a090010.camsv":0 [fmt:SRGGB10_1X10/4096x3072]'
v4l2-ctl -d /dev/video0 --set-fmt-video=width=4096,height=3072,pixelformat=RG10
v4l2-ctl -d /dev/video0 --stream-mmap=2 --stream-count=1 --stream-to=frame766_full.raw
```

Processed full-resolution capture through libcamera/GPU SoftISP (`cam` picks
the largest debayer output within the sensor mode; allow ~120 frames for AE
to settle, ~94 ms/frame at 4096x3072):

```sh
cam -c 2 -C120 -s role=viewfinder,width=4096,height=3072 --file=full766.ppm  # -> 4092x3072
cam -c 3 -C120 -s role=viewfinder,width=3276,height=2464 --file=full355.ppm  # -> 3276x2464
cam -c 1 -C15 -s role=viewfinder,width=3280,height=2464 --file=full615.ppm  # -> 3276x2464
```

`libcamera-mtk-pipeline.patch` (commit `19180c7`) adds each stream
range's native maximum to `StreamFormats::sizes()`, so libcamera/PipeWire
caps now include the full-resolution debayer outputs in addition to the
common discrete sizes: IMX766 `4092x3072` and IMX355 `3276x2464`.
`cam -I` lists them, and GStreamer can negotiate/capture full-resolution
stills through PipeWire, for example:

```sh
gst-launch-1.0 -e pipewiresrc \
  target-object=libcamera_input._base_i2c-camera2_sensor_10 num-buffers=1 \
  ! video/x-raw,width=4092,height=3072 ! videoconvert ! jpegenc \
  ! filesink location=~/Pictures/Camera/fullres.jpeg
# IMX355 ultrawide: target-object=libcamera_input._base_i2c-camera_sensor_1a,
# width=3276,height=2464
```

Verified: one-frame PipeWire JPEG captures produced 4092x3072 (1.69 MB) and
3276x2464 files; a 30-frame 4092x3072 `fakesink` run completed in ~5.1 s
(~6–8 fps including startup), so 1080p remains the preview default. Stop
returned the lens to `suspended`/`cam0-afvdd` disabled, panel stayed
`bl_power=0`/DPMS `On`, no new oops. Note: GNOME Snapshot 51's Aperture
still caps viewfinder/still selection at height <=1080, so Snapshot itself
still previews and saves its normal 1920x1080 JPEG even though the
libcamera/PipeWire caps now offer full resolution; making Snapshot itself
switch to full-res stills would require an Aperture/Snapshot change (or
forcing the PipeWire preview to full-res at the cost of ~6–8 fps/AF speed).

### GUI app path (GNOME Snapshot)

Installed `snapshot` 51.0 (GNOME Camera, GStreamer `pipewiresrc` + camera
portal). GDM stays disabled at boot; `device/install-fedora.sh` now enables GDM
autologin for the desktop user so starting GDM manually avoids the greeter
(Phosh/on-screen keyboard issues). The user chose to keep autologin enabled
because GDM is not started at boot.

Verified GUI path: GDM started manually -> autologin to the Phosh session ->
Snapshot launched under a proper systemd app unit
(`app-org.gnome.Snapshot@<id>.service`) so xdg-desktop-portal sees app ID
`org.gnome.Snapshot` -> camera portal permission granted -> Snapshot opens
`OpenPipeWireRemote` and renders live IMX355 frames (Snapshot requests
1920x1080 XRGB8888/sRGB). With the tuning file and libcamera rotation patch
above, Snapshot's preview is upright, correctly proportioned, normal contrast,
and neutral (no longer washed-out/purple/green); verified with a book in view.
Sensor controls during live preview when the scene is dim still reach
`exposure=1296` / analogue gain 16x, so the 8-bit RAW path shows visible grain
in low light. Note: the camera portal permission is stored in the
portal PermissionStore per app ID. Launching `snapshot` directly from a plain
SSH shell gives an empty app ID; D-Bus activation from the Phosh app grid starts
`dbus-:1.x-org.gnome.Snapshot@…service`, which the portal also treats as an
empty app ID. Grant permission for both `org.gnome.Snapshot` and `""` (or
launch under an `app-org.gnome.Snapshot@…service` unit); verified live preview
with the granted empty-app-ID permission. A native non-portal check also works:
`gst-launch-1.0 pipewiresrc target-object=libcamera_input._base_i2c-camera_sensor_1a
! videoconvert ! videoscale ! video/x-raw,width=1080,height=608 ! waylandsink
fullscreen=true` displayed live IMX355 frames without the portal. Touch input
was blocked by the old `nord2t-screen` grab bug; fixed separately (it now syncs
external `bl_power` changes).

## Camera module parameters and DT routing

- `mtk-seninf`: MT6893 CSI port / SENINF MUX / CAM MUX / pixel mode / settle /
  HS trail come from the sensor endpoint DT properties (`seninf_in0_ep` for
  IMX355, `seninf_in1_ep` for IMX766, `seninf_in2_ep` for IMX615); no routing
  module parameters. The temporary diagnostic override/debugfs patch was
  removed after the IMX766 route was confirmed as CSI port 2.
- `nord2t_fan53870`: table-driven rails: LDO4 2.8 V (cam2 AVDD), LDO2 1.2 V
  (cam2 DVDD), LDO3 2.8 V (cam0 AVDD_1, seq mask 0x07), LDO6 2.8 V (cam0
  AFVDD, seq mask 0x38, left off except VCM use), LDO7 2.9 V (cam1 AVDD,
  seq mask 0x07), and LDO1 1.1 V (cam1 DVDD, seq mask 0x07). It never lowers
  GPIO29 (shared panel enable) and never touches panel LDO5; on this handset
  fan53870 enable reads `0x10` (LDO5 only) with LDO1 off at idle, confirming
  the panel uses LDO5 (non-rev3 board path).
- `kernel/config` + `0014-camera-mt6893-support.patch`: arm64
  `ARCH_FORCE_MAX_ORDER=11` (8 MiB max contiguous block) so the 2048x1152
  16-bit CAMSV/VB2 buffers (4,718,592 bytes, order 11) allocate; previously
  MAX_PAGE_ORDER=10 (4 MiB) made them fail with `dma alloc ... failed`.
  `CONFIG_PAGE_BLOCK_MAX_ORDER` stays 10.
- `mtk-camsv`: `out_mode` (0=RAW8 via PAK, 1=RAW10 MediaTek packed,
  2=16-bit unpacked 16-bit LE with 10-bit sample left-aligned by 4 bits,
  3=auto default: 2 on MT6893, 0 on other SoCs). MT6893 out_mode=2 uses
  `MODULE_EN.PAK_EN|PAK_SEL=1`; values are `V << 4` (bits 13:4). `out_mode` is
  load-time only (0444).
- Debugfs: `mtk-camsv` exposes `stats`/`regs`; `mtk-seninf` exposes `regs`.
- `nord2t-camera.service` (oneshot, enabled in `device/install-fedora.sh`,
  ordered after `systemd-udevd` and before `gdm`/`display-manager`) loads the
  camera stack automatically at boot via `/usr/local/sbin/nord2t-camera`. It
  loads `nord2t_fan53870`, videobuf2 modules, `v4l2-cci`, `ak7375`, `imx355`,
  `imx766`, `imx615`, `mtk-camsv`, `mtk-seninf` in order (skipping
  already-loaded modules), waits boundedly for `/dev/media0` + `/dev/video0`,
  and verifies `ak7375`/`imx355`/`imx766`/`imx615` are bound, logging a clear
  error on failure. Cold-boot verified for the rear cameras (commit `24a5424`,
  reviewer PASS): service active/exited 0 in ~2 s, sensors and lens bound,
  `cam -l` listed cameras, and starting GDM showed `imx766`/`imx355` in
  PipeWire without any manual `insmod`; lens stayed `suspended`,
  `cam0-afvdd` disabled, panel `bl_power=0`/DPMS `On`, no oops. IMX615 was
  added to the same loader and binding check with patches `0014`, `0018` and
  `0019`.

## Capture recipe (10-bit IMX355 / C-PHY IMX766 / D-PHY IMX615)

At boot `nord2t-camera.service` loads the modules from
`/usr/local/lib/nord2t/$(uname -r)` automatically (see above). For manual
debugging/reload in the same order:
`nord2t_fan53870`, `videobuf2-common`, `videobuf2-memops`, `videobuf2-v4l2`,
`videobuf2-dma-contig`, `v4l2-cci`, `ak7375`, `imx355`, `imx766`, `imx615`,
`mtk-camsv`, `mtk-seninf`. (`nord2t_fan53870` must be loaded first or sensor
probe defers and no `/dev/v4l-subdev*` nodes appear. `ak7375` needs the
fan53870 LDO6 regulator and provides the IMX766 `lens-focus` ancillary subdev.)

With the default `mtk-camsv` (`out_mode=3` -> effective 2 on MT6893), the
video node is 16-bit `RG10` (IMX355 1280x720 = 1,843,200 bytes/frame; IMX766
2048x1152 = 4,718,592 bytes/frame; IMX615 1640x1232 = 4,040,960 bytes/frame,
3280x2464 = 16,163,840 bytes/frame). The 10-bit sensor sample is left-aligned
by 4 bits in the little-endian 16-bit word (`V << 4`, bits 13:4; e.g. black
64 -> 0x400, white 1023 -> 0x3FF0).

IMX355 (D-PHY, CSI port 1):

```sh
media-ctl -d /dev/media0 -R '"1a004000.seninf" [0/0 -> 4/0 [1]]'
media-ctl -V '"imx355 4-001a":0 [fmt:SRGGB10_1X10/1280x720]'
media-ctl -V '"1a004000.seninf":0 [fmt:SRGGB10_1X10/1280x720]'
media-ctl -V '"1a090010.camsv":0 [fmt:SRGGB10_1X10/1280x720]'
v4l2-ctl -d /dev/video0 --set-fmt-video=width=1280,height=720,pixelformat=RG10
v4l2-ctl -d /dev/video0 --stream-mmap=4 --stream-count=1 --stream-to=frame.raw
```

IMX766 (C-PHY, 3 lanes, CSI port 2; set the route before formats):

```sh
media-ctl -d /dev/media0 -R '"1a004000.seninf" [1/0 -> 4/0 [1]]'
media-ctl -V '"imx766 5-0010":0 [fmt:SRGGB10_1X10/2048x1152]'
media-ctl -V '"1a004000.seninf":1 [fmt:SRGGB10_1X10/2048x1152]'
media-ctl -V '"1a090010.camsv":0 [fmt:SRGGB10_1X10/2048x1152]'
v4l2-ctl -d /dev/video0 --set-fmt-video=width=2048,height=1152,pixelformat=RG10
v4l2-ctl -d /dev/video0 --stream-mmap=1 --stream-count=1 --stream-to=frame766.raw
```

IMX615 (D-PHY, 4 lanes, CSI port 0 via SENINF input port 2, 7-bit 0x10):

```sh
media-ctl -d /dev/media0 -R '"1a004000.seninf" [2/0 -> 4/0 [1]]'
media-ctl -V '"imx615 4-0010":0 [fmt:SRGGB10_1X10/1640x1232]'
media-ctl -V '"1a004000.seninf":2 [fmt:SRGGB10_1X10/1640x1232]'
media-ctl -V '"1a090010.camsv":0 [fmt:SRGGB10_1X10/1640x1232]'
v4l2-ctl -d /dev/video0 --set-fmt-video=width=1640,height=1232,pixelformat=RG10
v4l2-ctl -d /dev/video0 --stream-mmap=1 --stream-count=1 --stream-to=frame615.raw
```

For IMX615 3280x2464 (custom5, 2x2 binned), use 3280x2464 in the same
sensor/SENINF/CAMSV/video format calls. Sensor test patterns use each sensor's
subdev by name (probe order can swap `v4l-subdevN`): `v4l2-ctl -d
/dev/v4l-subdevN --set-ctrl=test_pattern=N` (0 disabled/real sensor, 2 colour
bars with white 0x3FF0, 3 fade bars, 4 PN9). Reset controls to defaults
(`test_pattern=0`, IMX355 `exposure=642`/`analogue_gain=0`, IMX766
`analogue_gain=0`, IMX615 `exposure=0x09ce`/`analogue_gain=64`,
`digital_gain=256`) after testing.
The mode-0 `RGGB` 8-bit path remains available with `insmod mtk-camsv.ko
out_mode=0`.

## Future ideas

- **Nord 2T camera ISP/post-processing module (first GPU stage implemented).**
  The standalone GPU ISP library (`libnord2t-isp.so` + small libcamera hook)
  now provides denoise, edge-aware sharpening and stable AWB on the IMX766 GPU
  path; see "Nord 2T GPU ISP library" above. Remaining ideas: calibrated
  IMX766-specific CCM/AWB and lens-shading correction, multi-frame HDR/noise
  stacking, and a Snapshot-facing quality preset. Keep the generic soft-ISP
  pipeline, raw capture path and `mode: cpu` / `mode: gpu` fallbacks intact.

## References

- Vendor kernel: `https://github.com/OnePlusOSS/android_kernel_oneplus_mt6893`
  branch `oneplus/mt6893_14_14.0.0_nord_2t_5g` (`a5cdca1`)
- MT8183 community camera: `https://github.com/vpavlin/mt8183-camera`
  (raw path + libcamera soft-ISP + docs/upstreaming.md)
- Mainline ISP3.0 series (MT8365): BayLibre patches v8 (Jan 2025) for
  `mtk-seninf` / `mtk-camsv`
- Existing mainline sensor driver: `drivers/media/i2c/imx355.c`
- `docs/boot.md`, `docs/pitfalls.md`, `docs/gpu.md` (display/DRM details that
  must stay intact while adding camera power/clock nodes)

## Progress log

- 2026-12-28: iter1/iter2/iter3 kernels flashed; DTS adds camera-probe node,
  I2C4/I2C8, PMIF `CLK_TOP_CAMTG2_SEL` (26 MHz clk26m parent for bring-up),
  MT6359 vcamio (1.8 V). `nord2t_cam_probe.ko` built by `install/2-build.sh`.
- iter3: camera probe reached MCLK 26 MHz + vcamio 1.8 V, but MTK hardware I2C4/8
  transfers timed out (-110); IMX355 ID read failed with no sensor power.
- iter4: switched camera buses to i2c-gpio; i2c4-camera at GPIO139/140 works.
  i2c8/GPIO122/123 is already the board's `i2c-speaker` bus (shared with fan53870
  at 0x35 and speaker amps 0x34/0x37); a separate i2c-fan node deferred on the
  GPIOs, module probe dereferenced NULL fan_bus -> oops (recovered, no flash).
- iter5 WIP: reuse shared `i2c_fan: i2c-speaker` bus, apply pinctrl there, add
  NULL adapter checks. Built (`nord2t-boot.img` sha256 `5e728b70…`), not flashed
  yet (reboot-to-bootloader attempt missed fastboot; host command hung in
  `fastboot flash`; new `scripts/phone-flash-boot.sh` enforces hard timeouts).
- New helpers: `scripts/phone-flash-boot.sh IMAGE` (timeout-guarded reboot to
  bootloader, slot/unlock check, flash boot_b, wait SSH) and
  `scripts/phone-screen.sh off|on|status` (backlight bl_power over SSH).
- 2026-12-28 iter5 SUCCESS: flashed iter5 via `scripts/phone-flash-boot.sh`
  (fastboot up 22 s, SSH back 10 s). Camera probe loaded with no oops:
  - `fan53870` on shared bitbang I2C (GPIO122/123) product ID `0x01`;
  - LDO4 = AVDD 2.8 V, LDO2 = DVDD 1.2 V written OK;
  - MT6359 `vcamio` 1.8 V enabled OK;
  - `CLK_TOP_CAMTG2_SEL` = 26 MHz (clk26m) enabled OK (probe only; 24 MHz
    parent still needed for streaming);
  - IMX355 reset GPIO145 high; **chip ID read 0x0355 from 7-bit 0x1a on
    bitbang I2C4 (GPIO139/140) on first try**.
  Screen kept ON during bring-up (per user); module powers rails off after probe.
- 2026-12-28 incident/fix: the probe originally lowered GPIO29 (`fan_en`) and
  disabled the fan53870 chip on exit; that also kills the panel/display rail,
  so GDM/gnome-shell kept running, DPMS stayed On and `bl_power=0`, yet the
  panel was black. Fixed: request `fan-en` as `GPIOD_OUT_HIGH` and never lower
  it; only camera LDO2/LDO4 are cleared. Lesson: keep the screen ON during
  bring-up and get a reviewer pass on every kernel/module change before testing
  (see `AGENTS.md`). Reboot with the probe unloaded restores the display.
- 2026-12-28 iter6 built (not yet flashed): `kernel/patches/0015-camera-pipeline.patch`
  adds MT6893 SENINF (CSI PHY 2.0) and CAMSV V4L2 drivers, camsys gate clock
  provider, PMIF CAM/SENINF/CAMTG2 muxes + UNIVPLL factors, CAM power domain,
  and DT nodes for `seninf`, `camsv0`, mainline `sony,imx355` (24 MHz CAMTG2,
  CSI port/module-param tunable), and `nord2t,fan53870` (LDO2/LDO4 only).
  `kernel/modules/nord2t_fan53870.c` registers the camera rails. Media config
  enables `VIDEO_IMX355=m`, `MTK_SENINF30=m`, `MTK_CAMSV=m`; their modules
  depend on `videobuf2-{common,memops,v4l2,dma-contig}.ko` and `v4l2-cci.ko`,
  all copied by `install/2-build.sh`.
- Iter6 reviewer gate (camera session): first pass FAIL only for missing
  dependency modules in the package; fixed by packaging the videobuf2/v4l2-cci
  modules and by fixing camsv probe cleanup/IRQ ordering, subdev finalize error
  handling, duplicate mutex init, and unregister device pointer. Non-blocking:
  CAM power-domain clocks added; old `camera-probe` DT node disabled.
- Test load order (manual, from `/usr/local/lib/nord2t/$(uname -r)`):
  `nord2t_fan53870.ko`; then `videobuf2-common.ko`, `videobuf2-memops.ko`,
  `videobuf2-v4l2.ko`, `videobuf2-dma-contig.ko`, `v4l2-cci.ko`; then
  `imx355.ko`, `mtk-camsv.ko`, `mtk-seninf.ko`.
- 2026-12-28 iter6 first boot (phone on iter5 before flash had booted headless
  because GDM is disabled at boot; screen stayed on LK splash — normal). Flash
  via `scripts/phone-flash-boot.sh` succeeded, SSH up in 10 s; `dmesg` showed
  `power-domain@19: failed to power on domain: -110`, leaving GPU/audio
  unbound. Diagnosis via `/sys/kernel/debug/regmap`: CAM PWR_STATUS bit23 was
  already set and `CAM_PWR_CON=0x110d` (SRAM PDN restored); `STA1_2=0xf2` with
  CAM bus-protect bit still set. Vendor `clk-mt6885-pg.c` releases CAM/RAWA/B/C
  protect bits without checking ACK, matching mainline `BUS_PROT_IGNORE_CLR_ACK`.
  Added patch 0016 (follow-up fix) and rebuilt (`29896027…`).
- Iter6 packages `videobuf2-common/memops/v4l2/dma-contig.ko` and
  `v4l2-cci.ko`; installed v4l-utils 1.32.0 + libcamera-tools 0.7.2 on Fedora.
- Next: confirm re-review of 0016, flash `29896027…`, load modules, inspect
  `/dev/media*` and capture IMX355 test-pattern via `v4l2-ctl --stream-mmap`;
  tune SENINF CSI port/CAM MUX/pixel mode/settle-trail knobs if needed, then
  libcamera soft-ISP + PipeWire.
- Iter6 second boot (`29896027…`): scpsys/CAM power domain fixed; panfrost
  and audio bind normally. Modules load, `/dev/media0` graph is
  `seninf → camsv → /dev/video0` (5376x4032 BA81), but mainline `imx355` failed
  probe with `pin GPIO29 already requested by 2-0035` because its DT node shared
  `camera_probe_pins` with `fan53870`. Patch 0017 splits the groups:
  `camera_fan_pins` (GPIO29 only) for fan53870, `imx355_pins` (reset GPIO145 +
  CMMCLK2 GPIO151) for the sensor.
- 2026-12-28 iter6 capture working: CSI port guess was wrong; a bounded
  port/CAM-MUX sweep found the IMX355 route is **CSI port 1, SENINF MUX 0,
  CAM MUX 3** (`mt6893_csi_port=1` now the module default in patch 0018).
  With that route, test patterns produce frames, but with the MT8183-derived
  PAK mapping the frame had every odd byte zero (16-bit-ish layout). MT6893
  CAMSV PAK modes are **8=RAW8, 9=RAW10, 10=RAW12, 11=RAW14** (the table's
  reversed mapping gives 0..3; patch 0018 adds 8 for mt6893). With PAK=8,
  `1280x720` RGGB captures are clean full-width 8-bit Bayer: test pattern 0
  (disabled/real sensor) gives dark values ~64, pattern 2 gives 0/255 colour
  bars, pattern 4 gives uniform PN9 values. `out_mode=1` (`pRAA`, 1600 B/line)
  also works with PAK=9 (little-endian 10-bit packed, for inspection).
  Example setup: `media-ctl -V '"imx355 4-001a":0 [fmt:SRGGB10_1X10/1280x720]'`,
  same on `"1a004000.seninf":0` and `"1a090010.camsv":0`,
  `v4l2-ctl -d /dev/video0 --set-fmt-video=width=1280,height=720,pixelformat=RGGB`,
  then `v4l2-ctl -d /dev/video0 --stream-mmap=4 --stream-count=1 --stream-to=...`.
  Rebuilt final iter6 boot image `7d7eb3eb…` (patches 0001–0018) after reviewer
  PASS on 0018; flashed and verified default module params (`mt6893_csi_port=1`)
  capture clean frames and `mtk-camsv`/`mtk-seninf`/`imx355` bind with healthy
  scpsys/panfrost/audio.
- Real-scene check: with test_pattern disabled, default exposure/gain is
  dark-frame noise (raw ~64, std 0.5), but max exposure/gain
  (`exposure=1296`, `analogue_gain=960`, `digital_gain=1023`) resolves a real
  scene (bottle/label visible; noisy and green-tinted before AWB/ISP).
  Confirms the raw sensor path is genuinely imaging, not just test patterns.
- 2026-12-28 camera cleanup (patch 0019): retired `nord2t_cam_probe` and the
  disabled DT probe node/pins; moved MT6893 SENINF routing/PHY timing to DT
  endpoint properties; made fan53870 table-driven (GPIO29 invariant kept);
  added CAMSV `.owner`, IRQ mask/ack + `synchronize_irq()` teardown ordering,
  and removed unused CAMSV override parameters. Reviewer PASS on commits
  `2607b65..b63774e`; rebuilt boot image `9c7cfcff3311df3e2593b603d483947f6c8fa006553cc1730a707999f8d2ad20`
  (patches 0001–0019; packaged modules verified: no `nord2t_cam_probe.ko`,
  `mtk-seninf` has no MT6893 routing params, `mtk-camsv` only `out_mode`);
  flashed to `boot_b` and archived at `tmp/nord2t-work/camera/iter7/` and
  `camera/known-good/`. Phone booted healthy (CAM power domain/scpsys,
  panfrost, aw882xx; screen `bl_power=0` on). Loaded modules in documented
  order; media graph `imx355 → seninf → camsv → /dev/video0`; regression:
  patterns 0,2,3,4 captured 921600 bytes each at 1280x720 RGGB — pattern 0
  dark mean 64.76 std 0.64, pattern 2 values {0,255}, pattern 3 128 fade
  levels, pattern 4 all 256 values; patterns 2–4 byte-identical to iter6
  known-good; 3 extra start/stop cycles byte-identical pattern 2; 7 SENINF
  starts logged `port 1 mux 0 cam_mux 3 pixmode 0 ... settle 16 trail 52`;
  CAMSV errors 0; controls reset (`test_pattern=0`, `exposure=642`,
  `analogue_gain=0`, `digital_gain=256`).
- Real-scene check on the cleanup image (user set up/pointed the phone): both
  captures 921600 bytes, CAMSV errors 0, previews in
  `tmp/camera-shots/real-cleanup.html`. Default exposure/gain raw values
  62–76 (mean 64.67, std 0.63; very dark, auto-stretch shows faint outline);
  max exposure/gain (`exposure=1296`, `analogue_gain=960`,
  `digital_gain=1023`) raw 0–255 (mean 138.53, std 46.50) resolves the lit
  bottle/BAIKAL label scene clearly (green/magenta pre-AWB cast). Controls
  reset to defaults afterward.
- 2026-12-28 userspace bring-up (CLI + PipeWire): libcamera simple pipeline
  initially matched `imx355` raw-only; software ISP failed because no dma-buf
  provider. Enabled `CONFIG_UDMABUF=y` (reviewer PASS, image `4415538e…`
  flashed to `boot_b`; archived in `camera/iter8/` and `camera/known-good/`),
  added udmabuf/video-group udev rule and `usermod -aG video neo`. Enabled
  `software_isp: true` for `mtk-seninf` in `/etc/libcamera/configuration.yaml`;
  SoftwareIsp then produced processed streams via Mali-G77 EGL debayer. AE
  initially left gain at 0 because Fedora 0.7.2 lacks IMX355
  `CameraSensorHelper`; backported upstream helper via
  `build-libcamera-ipa.sh` (built/installed in isolated proxy; gain range now
  1–16, AE ramps gain/exposure). `cam` CLI captured 1280x720 processed PPM;
  sensor test pattern 2 through `cam` gives full-range bars. Installed
  `pipewire-plugin-libcamera`; WirePlumber seat-gating config exposes
  `imx355 [libcamera]`; `gst-launch-1.0 pipewiresrc` captured a 1280x720 PNG
  through PipeWire (test pattern 2 full-range bars, test pattern reset to 0).
  Current phone view was dark during CLI checks, so real-scene AE/AWB visual
  verification continued with the GUI test.
- 2026-12-28 GUI path (GNOME Snapshot 51.0, portal + PipeWire): installed
  `snapshot` (approved by user), enabled temporary GDM autologin (kept enabled
  per user because GDM stays disabled at boot), started GDM manually and
  auto-logged into the Phosh session. Touch/keyboard did not respond in the
  greeter or Phosh session (separate input issue). Verified portal path:
  granted camera permission for `org.gnome.Snapshot` via the portal
  PermissionStore, launched Snapshot as a systemd app unit so portal derives
  app ID `org.gnome.Snapshot`, and Snapshot called `OpenPipeWireRemote` and
  displayed live IMX355 frames (preview screenshot shows the scene; controls
  `exposure=1296`, `analogue_gain=681`, `digital_gain=1023`). Portal/PipeWire/
  libcamera/soft-ISP GUI path works end-to-end; touchscreen issue and image
  tuning/static sensor properties remain separate follow-ups.
- 2026-12-28 image-quality/orientation pass (userspace, no kernel change):
  - Raw dark frame at minimum exposure measured black floor 64 in the CAMSV
    RAW8 output (sensor lens cover/unlit); libcamera's uncalibrated default
    black level is 16, which lifted blacks to ~20% and caused the milky
    washed-out preview and purple/green cast. Added
    `device/rootfs/usr/share/libcamera/ipa/simple/imx355.yaml` with
    `blackLevel: 16384` (64 in 8 bits, 16-bit tuning format) and the upstream
    IMX355 CCMs (2920/3630/4550/5580 K).
  - Added `libcamera-imx355-properties.patch` (IMX355 pixel size 1.12 µm,
    test-pattern map for the mainline driver, 2-frame delays, back-camera
    location, rotation 90° default). Book test showed raw sensor output is
    upside down, not mirrored; the phone is lying on its left side horizontally
    and the requested correction is 90° clockwise from the 180° book view.
    The 90° rotation is reported as `Orientation::Rotate90` (sensor flips off,
    since transpose is not a flip) through PipeWire/GStreamer orientation
    metadata; Snapshot's viewfinder applies it and displays the book upright
    for the side-lying phone. Default location/rotation logs now come from the
    patch; the static properties warning is gone and the source is named
    `Built-in Back Camera`.
  - Extended `build-libcamera-ipa.sh` to build both the patched
    `ipa_soft_simple.so` and `libcamera.so.0.7.2` from libcamera 0.7.2, with
    GPU debayer enabled (`-Dsoftisp-gpu=enabled`, `-O2`) using the
    `mesa-libEGL-devel` build dependency added to `device/install-fedora.sh`.
    Meson staging removes the build RUNPATH (`readelf -d` shows no
    RPATH/RUNPATH); originals backed up in `/usr/local/lib/nord2t/libcamera-orig/`.
    A CPU-debayer-only build was tried first: it ran slower and had a bad
    dark/green result with CCM, so GPU debayer (Mali-G77) is required.
  - Verified `cam` processed 1280x720 PPM (upright book text, mean RGB
    ~92/94/90, AE gain reaches 16x in the dim room), native GStreamer preview
    1280x720 -> 1080x608 (correct aspect, upright), and Snapshot portal
    preview (1920x1080, upright). Remaining image limits: 8-bit CAMSV RAW8
    output (192 levels above black), no soft-ISP denoise/bad-pixel correction,
    dim-room max gain noise; full-res 3280x2464 still ENOMEM.
- 2026-12-29 quick capture test + pink-highlight fix:
  - Snapshot still capture verified: shutter saved a 1920x1080 JPEG to
    `~/Pictures/Camera/` (EXIF orientation present); preview/capture path works.
  - User reported bright areas pink and heavy noise. Raw capture at max
    exposure/gain showed no raw wrap (max 252, black floor 64), but processed
    frames with the full CCM had huge channel clipping (e.g. ~64% pixels with
    chroma spread >25; pink-speckle count thousands) because negative CCM
    terms clip the noisy 8-bit signal. A 35% blended CCM reduced but still
    showed the issue (35% chroma spread, thousands of pink pixels); disabling
    CCM gave ~15% chroma spread and almost no pink pixels while keeping
    reasonable colors. Removed CCM from the default IMX355 tuning file until a
    10-bit raw path and/or denoise is available; note snapshot JPEG/monochrome
    captures still show sensor grain at 16x gain.
  - After long s2idle suspend/resume, Phoc failed its DSI-1 swapchain test and
    stopped repainting (touch input still reached libinput); restarting GDM +
    nord2t-screen recovered the UI. Unrelated to camera; worth a separate
    display/suspend follow-up.
- 2026-12-29 bright-light clipping diagnosis:
  - With a bright light shining into the camera, the preview/photo shows large
    magenta/green/blue speckle bands (not just soft white clipping). Raw V4L2
    capture (`/dev/video0`, 1280x720 RGGB, no libcamera/CCM) under the same light
    is visibly corrupted too: max-exposure frame has ~15.6k pixels at 255 and
    ~10.3k pixels at <=10, with wrap/speckle contours around the highlight.
    This confirms the CAMSV `out_mode=0` PAK RAW8 path wraps/clips the 10-bit
    sensor range; it is not solely a CCM/ISP issue.
  - Fix is kernel-side: switch CAMSV to 10-bit packed (`out_mode=1`) or 16-bit
    PAK-off (`out_mode=2`) output and teach libcamera/tuning to consume that
    format (black level/packing adjusted), then reviewer-gate and flash `boot_b`.
  - Follow-up probes: `out_mode=2` fails on MT6893 (`irq error 0x10000` IRQ
    storm, 0 frames). `out_mode=1` works but is not true 10-bit: decoded
    values are the sensor low 8 bits shifted left 2 (`low8 << 2`), so
    highlights wrap every 256 counts. PAK values `8/9` came from the reversed
    mapping +8 workaround; MediaTek CAMSV tables use `pak=6` for RAW10 and
    `pak=7` for RAW8. Temporary probe-knob patch `0020-camera-raw10-test-knobs`
    (commit `166c315`, reviewer PASS) is loaded as test modules only, not
    flashed, to find the correct CAMSV/SENINF bit-width configuration; remove
    it before the final fix.
  - WirePlumber crashed once (core-dump) while Snapshot restarted during the
    tuning reload; Snapshot showed "Could not start camerabin / target not
    found" until a new Snapshot instance started and worked. Keep an eye on
    whether this recurs outside a service-restart-under-active-camera case.
- 2026-12-29 true 10-bit CAMSV fix (kernel + libcamera):
  - Root cause: on MT6893, CAMSV `out_mode=2` (16-bit unpacked) requires
    `MODULE_EN.PAK_EN | PAK_SEL` (PAK_SEL = BIT(3)) with `PAK=0`. Without
    PAK_SEL the path reduced pixels to `(V & 0xFF) << 2`; with PAK_SEL=1 the
    CAMSV writes its 14-bit internal bus layout: full 10-bit sample
    left-aligned by 4 bits in a 16-bit little-endian word (`V << 4`, bits
    13:4). Probe tests confirmed `0x3FF -> 0x3FF0`, `0x123 -> 0x1230`,
    `0x300 -> 0x3000`, and PN9 covering the full 10-bit range.
  - Final kernel commit `79315d2` replaces the temporary probe-knob patch
    with `kernel/patches/0020-camsv-16bit-output.patch`: default `out_mode=3`
    auto (2 on MT6893, 0 elsewhere), explicit `0/1/2` still override,
    MT6893 16-bit entries set `PAK_EN|PAK_SEL` and skip legacy PAK
    reversal/+8. Reviewer PASS on `0bddb55..fb0a291`.
  - Libcamera commits `fb0a291` + `3ee6677` (incremental reviewer PASS) add
    left-aligned unpacked `*10` conversion to 8-bit (`v >> 6`) while keeping
    the MediaTek packed `*10_CSI2P` path; `imx355.yaml` `blackLevel` is 4096
    (16 in 8-bit). `build-libcamera-ipa.sh` rebuilt and installed on phone.
  - Built boot image `8add610d3ee096fdc2ca822f0b6ed182f824fe92b967c7d255e56f16ff79667e`
    (kernel `#15`); only `boot_b` flashed with `scripts/phone-flash-boot.sh`.
    Healthy boot (scpsys/panfrost/audio/screen); new modules installed in
    `/usr/local/lib/nord2t/7.3.3-nord2t+/`; image archived at
    `tmp/nord2t-work/camera/iter9/`; rollback known-good `4415538e…` kept in
    `camera/known-good/`.
  - Raw verification (default auto out_mode, `RG10` 1280x720, 1,843,200
    bytes/frame): pattern 2 gives `{0, 16368}` (0/1023 shifted <<4), pattern 4
    gives 964 distinct values across the full range, all low4 bits zero and
    top2 zero; dark scene gives 10-bit values 63..79 (black ~64), all bits
    present; frames 20/20, scratch 0. Processed `cam` with test pattern 2
    during streaming produced full color bars (15 unique colors, channels
    254/255, no washout/rainbow), `MediaTek RAW10 conversion enabled` logged.
  - Caveat: an intermittent masked `IMGO_ERR` IRQ storm (`status 00010000`)
    can still appear on some raw/cam starts; frames are still delivered
    correctly and the existing guard masks error IRQs after 64. This looks
    like the pre-existing no-FBC buffer re-arm/startup race (unchanged by the
    10-bit patch) and should be revisited when cleaning up CAMSV IRQ/DMA
    handling. Camera modules still require manual loading after reboot
    (future boot-service task in the plan).
  - Interactive GDM/Snapshot test feedback (2026-12-29): bright-light overflow
    fixed and noise slightly lower, but preview dropped to ~1 fps and the image
    looked gray/washed. Root cause of the low FPS was the single-threaded RAW10
    conversion reading the CAMSV DMA buffer over the whole frame: moving the
    conversion into the per-thread debayer line-copy path (64-bit loads, four
    pixels per iteration) restored ~60 fps in `cam`/PipeWire at 1080p
    (`Debayer processed 30 frames ... 11593 us/frame` in WirePlumber; 60 fps
    `fpsdisplaysink`). Added a light edge-preserving 3x3 denoise filter in the
    debayer threads for the MT6893 left-aligned path and a low-light libcamera
    patch that runs the IMX355 at 30 fps by extending VBLANK (frame length
    2612, exposure max 2602, vblank 1532 on the 1920x1080 path) so AE can use
    ~2x longer exposure before analogue gain. Verified 2026-12-29 with the
    camera unblocked: `cam` log `Low-light exposure (30 fps v4): vblank 1532
    (frame length 2612), exposure max 2602`; exposure ~1141, analogue gain 903
    (~8.5x) instead of 16x; PipeWire preview steady ~30.0 fps; processed scene
    captured with clean highlights and visible denoise. User interactive
    check of final noise/color still needed. Lowlight patch is
    `device/rootfs/usr/local/lib/nord2t/libcamera-mtk-lowlight.patch`.
  - Fixed green-tint line artifact in denoise v8 (2026-12-29): the denoise
    pass inferred 3 bytes/pixel from `Debayer::outputPixelFormat_`, but the
    CPU debayer never set that member and PipeWire/cam negotiated
    `XRGB8888` (4 bytes/pixel). It therefore processed only the first 3/4 of
    each row (1440 of 1920 pixels) with misaligned channel offsets, producing
    a sharp boundary at x=1440 and a green cast on one side (verified with
    sensor test pattern 3 and scene captures). Set `outputPixelFormat_` from
    the negotiated output config; v8 matches the no-denoise test-pattern
    output and removes the boundary.
  - Added live tuning overrides (2026-12-29): `libcamera-mtk-livetune.patch`
    reloads `/run/nord2t/camera-tune.conf` in `DebayerCpu::process`; the
    `nord2t-cam-tune` helper validates the user config and writes the runtime
    file atomically. Verified on phone while streaming: `saturation=0` gave
    exact grayscale test-pattern frames, `saturation=2` increased chroma,
    and `denoise_strength=0`/gamma/AWB-scale overrides ran without errors;
    `reset` restores defaults. Restored upstream IMX355 CCM matrices in
    `imx355.yaml` now that denoise works.
- Next: user interactive bright-light/noise/Snapshot check, investigate the
  intermittent masked IMGO_ERR storm, optionally add denoise/CCM tuning, check
  full-resolution capture, and continue IMX766 main-camera bring-up. Keep the
  working kernel on `boot_b` while iterating; roll back only if the kernel is
  unsafe/unbootable or the user requests it.
- 2026-12-29 interactive GDM/Snapshot test feedback (low-FPS/gray findings fixed later; see entries below):
  - Bright objects no longer overflow/wrap; image looks better than the old
    8-bit path and slightly less noisy.
  - Image looks a bit gray/washed out (likely CCM still disabled and/or tone
    tuning; may be left to the camera app's saturation/processing).
  - Preview framerate is very low (~1 fps vs smooth ~8 fps before). Logs from
    the test: WirePlumber configures `1920x1080-XRGB8888/sRGB`, libcamera
    input `1924x1080-RGGB-10 stride 3848` (CPU softISP, 4 threads), and
    `Debayer processed 30 frames in 2253529us, 75117 us/frame` (~13 fps
    debayer alone at 1080p, up from ~33 ms/frame at 1280x720). Under GDM the
    CPU cost of CPU debayer/softISP plus desktop compositing likely explains
    the ~1 fps preview; investigate CPU debayer/thread/input-size tuning for
    the desktop pipeline (and/or faster ISP path) as a follow-up.
  - `dmesg` around the test still shows masked `IMGO_ERR 0x10000` storm
    messages at `17:03`-`17:04` (frames still worked).
- Next camera candidate (requested after current pass): bring up the main
  50 MP rear camera (confirm exact sensor/model from DT/vendor sources; likely
  IMX766, with the existing IMX355 path as the template). Not started yet.
- 2026-12-29 IMX766 main rear camera bring-up (kernel + libcamera/PipeWire):
  - Confirmed on hardware the IMX766 is on **CSI port 2** (`CUSTOM_CFG_CSI_PORT_1`
    in vendor terms / SENINF index 2), SENINF MUX 0, CAM MUX 3, C-PHY pixel
    mode 0, 3 lanes, link 517030000 Hz, settle/trail 0x10; the earlier port 0
    DT guess was wrong. `0023` updated and temporary `0030` route/PHY override
    patch removed; 0024 context fixed.
  - Full `2048x1152` RG10 frames initially failed `VIDIOC_REQBUFS`/`vb2_dc_alloc`
    because `CONFIG_ARCH_FORCE_MAX_ORDER=10` capped allocations at 4 MiB.
    New `0030-camera-arm64-max-page-order.patch` changes arm64 Kconfig default
    to 11 (survives `olddefconfig`); `out/.config` and `auto.conf` verified 11,
    `CONFIG_PAGE_BLOCK_MAX_ORDER=10` unchanged. Reviewer PASS; image
    `45857a60…` flashed to `boot_b`; previous `501472fc…` archived.
  - Raw IMX766 verified: test pattern 2 gives 0x3FF0/0x0000 across 4,718,592
    bytes; pattern 0 gives real scene data. IMX355 1280x720 16-bit regression
    also passed. No SENINF IRQ/stall errors.
  - libcamera 0.7.2: added `libcamera-imx766-helper.patch` (linear
    16384/(16384-code), blackLevel 4096), `libcamera-imx766-properties.patch`
    (1.0 um pixel, test patterns, delays, rear location, rotation 90),
    `libcamera-mtk-seninf-routing.patch` (simple pipeline selects TRY+ACTIVE
    route per sensor, not in start() because routing resets formats), and
    `imx766.yaml` tuning (provisional reuse of IMX355 CCMs). Build script
    updated and verified on phone.
  - Verified end-to-end: `cam -l` lists camera 1 `.../sensor@10` (imx766) and
    camera 2 `.../sensor@1a` (imx355); `cam -c 1 -C300` and `cam -c 2 -C300`
    capture processed 1280x720 PPMs; WirePlumber exposes both as Sources
    (`libcamera_input._base_i2c-camera2_sensor_10` and
    `..._base_i2c-camera_sensor_1a`); PipeWire/GStreamer captures from both
    nodes work. Raw scene orientation matches IMX355 (Rotate90).
  - Fixed camera-switch hang (2026-12-29): WirePlumber crashed with
    `assertion "data->queuedRequests_.empty()" failed in stop()` when Snapshot
    switched away from IMX355 mid-stream because the simple pipeline only
    cancelled requests still in `conversionQueue_`. Added
    `libcamera-mtk-stop-cancel-requests.patch` to cancel all pending frame
    requests, rebuilt/installed on the phone, and verified four alternating
    interrupted `cam` captures (camera 1 and 2) plus repeated
    `pipewiresrc` start/kill cycles on both PipeWire camera nodes with no new
    core dumps or assertion failures (direct PID lookup confirms WirePlumber
    stayed alive). Non-fatal `FCQueue` uninitialised-FrameContext warnings
    remain at stop.
  - GPU debayer for IMX766/IMX355 (2026-12-29): added
    `libcamera-mtk-gpu-debayer.patch` (decoded left-aligned MT6893 RAW10 in the
    EGL shader, left-aligned `SwStatsCpu`, GPU 4-neighbour denoise pass,
    shared live-tuning parser in `Debayer`), switched default
    `software_isp.mode` to `gpu`, rebuilt/installed on the phone. Verified GPU
    captures on both sensors, live `nord2t-cam-tune update` (`contrast=1.2`
    -> `contrastExp 1.37638` on GPU), WirePlumber PipeWire 1920x1080 capture
    (`16.2 ms/frame`, 34.1% CPU vs CPU debayer `32.7 ms/frame`, 379.5% CPU),
    noise close to CPU with denoise (lap-std 1.22 vs 0.94), CPU fallback
    (`mode: cpu`) still works, and repeated interrupted captures/switch on both
    cameras produced no crash/new core. Full-res 4096x3072 mode work is next.
  - Fixed GPU colour lines + stream restart (2026-12-29): see patch/commit
    notes above (`libcamera-mtk-gpu-texel-alignment.patch` and
    `libcamera-mtk-stop-disconnect-buffers.patch`); user confirmed pink lines
    are gone in Snapshot. First camera swap occasionally shows black briefly;
    cold-start GPU frames were not black in CLI captures, likely stream/AE
    transition — watch if it persists.
  - Full-resolution stills (2026-12-29): added IMX766 4096x3072 vendor mode
    (`0031`, exact 128-register table), two link frequencies (517.03/798.17
    MHz), pixel-rate/link-freq control updates, and raised
    `ARCH_FORCE_MAX_ORDER` to 13 (`CONFIG_PAGE_BLOCK_MAX_ORDER=10` kept).
    Raised CAM clock to 624 MHz (`0032`, reviewer PASS) after the first 4096
    attempt failed with CAMSV TG/IMGO errors from a negative SENINF divider at
    416 MHz. Flashed boot image `89999ce2…` (#27) to `boot_b`; raw IMX766
    4096x3072 capture verified (25,165,824 B, 10-bit values 62..136, low4=0,
    top2=0), GPU processed capture 4092x3072 verified (bright floor image
    mean RGB 167/185/152 after 120 frames, ~94 ms/frame, occasional
    non-fatal CAMSV IMGO_OVERRUN 0x20000). IMX355 full-res processed
    3276x2464 verified as well. 50 MP 8192x6144 is not supported by CAMSV0
    (max width 5376, 96 MiB raw frame/order 15) and remains future work.
  - Notes/follow-ups: image is dark for the first few seconds in a dim scene
    until AE ramps exposure then gain (~300 frames / ~10 s for full settle;
    IMX766 reaches 64x analogue gain, IMX355 16x); 8192x6144/50 MP mode,
    OIS/VCM/AFVDD, calibrated IMX766 CCM, Snapshot full-res UI and the
    intermittent CAMSV IMGO error/overrun remain follow-ups.
- 2026-12-30 IMX615 front camera bring-up (image #36 verified):
  - Kernel patches `0040-camera-camtg0-clock.patch` (CMMCLK0
    `CLK_TOP_CAMTG_SEL` 211, mux 0x60/0x64/0x68 bits 16..18/gate 23/update
    22), `0041-camera-imx615-driver.patch` (new `imx615.c` with chip ID
    0x0615, 7-bit 0x10, 4-lane D-PHY, vendor init + custom2/custom5 tables,
    supplies avdd/dvdd/dovdd, runtime PM, exposure/gain/digital-gain/
    test-pattern/flip controls), and `0042-camera-imx615-front-dt.patch`
    (GPIO143 reset, GPIO149 CMMCLK0, `i2c4_cam` sensor@10, SENINF port@2
    CSI port 0/MUX 0/CAM MUX 3, fan53870 ldo7/ldo1, link frequencies
    284.4/267.32 MHz).
  - `nord2t_fan53870` gains LDO7 (2.9 V, BIT(6), reg 0x0a=0xbf, seq 0x0e
    mask 0x07) and LDO1 (1.1 V, BIT(0), reg 0x04=0x89, seq 0x0b mask 0x07),
    preserving GPIO29-high and panel LDO5; read back fan53870 enable `0x10`
    (LDO5 only) at idle on this handset before testing.
  - libcamera: `libcamera-imx615-helper.patch` (vendor gain units 64..4096,
    linear `code/64`, black level 4096), `libcamera-imx615-properties.patch`
    (0.8 um pixel, front location, rotation corrected to 90° after vendor
    270° rendered upside down, test patterns, delays), `imx615.yaml` tuning
    (provisional IMX355 CCM), and build script update.
  - Modes are 1640x1232 @30 fps (custom2, 4x4 binned) and 3280x2464 @30 fps
    (custom5, 2x2 binned); QSC lens-shading/EEPROM calibration is deferred
    and there is no VCM/PDAF path on this sensor.
  - Flashed image `8c2ce8f4…` (#36) to `boot_b` after reviewer PASS; archived at
    `tmp/nord2t-work/camera/iter16-imx615/nord2t-boot.img` (rollback #35
    `51bf719b…`). Cold boot: `nord2t-camera.service` active/exited 0 in ~2 s,
    `imx615 4-0010` bound, `cam -l` lists camera 1 front
    (`.../i2c-camera/sensor@10`), camera 2 rear (`.../i2c-camera2/sensor@10`)
    and camera 3 rear (`.../i2c-camera/sensor@1a`).
  - Raw IMX615 verified: 1640x1232 test pattern 2 gives 0..0x3FF0 (mean
    8223.9, low4=0, 4,040,960 B) and real frame 992..1248 (dim scene,
    4,040,960 B); 3280x2464 test pattern 2 gives 0..0x3FF0 (mean 8184,
    low4=0, 16,163,840 B) and real frame 976..1456 (16,163,840 B). Analogue
    gain 64..4096 changes the real-frame range as expected (exposure 500,
    dim scene: max 1088 at gain 64 vs 4224 at gain 4096).
  - libcamera/PipeWire verified: `cam -c 1 -C60` produced a 1280x720 @30 fps
    PPM (`/tmp/cam615.ppm`; dim scene mean 6.09, max 113); full-res
    `cam -c 1 -C15 ... 3280x2464` produced a 3276x2464 PPM (~15 fps after
    startup), with one known masked CAMSV `IMGO_ERR 0x10000` storm at start
    (frames still delivered). IMX766 (`cam -c 2`) and IMX355 (`cam -c 3`)
    still capture. Starting the user PipeWire/WirePlumber session exposes
    `imx615 [libcamera]` as source `Built-in Front Camera`
    (`libcamera_input._base_i2c-camera_sensor_10`); a 5-buffer
    `gst-launch-1.0 pipewiresrc target-object=... ! fakesink` capture
    returned 0.
  - After stopping streams all camera regulators are `disabled` (including
    `cam1-avdd`/`cam1-dvdd` and `cam0-afvdd`); fan53870 enable remains
    `0x03=0x10` (panel LDO5 only), LDO1/LDO7 sequence masks `0x0b`/`0x0e`
    read 0, panel stays `bl_power=0`/DPMS `On`, no oops. The scene was dim and
    the phone was not moved; lit-scene colour validation, calibrated IMX615
    CCM/AWB (currently provisional IMX355) and QSC lens shading remain
    follow-ups. An orientation test in Snapshot showed the initial vendor-based
    270° rotation upside down; switched to 90° and rebuilt libcamera.
- 2026-12-30 IMX766 per-unit QSC calibration (image #41 verified):
  - `0016-camera-imx766.patch` loads optional
    `/usr/lib/firmware/nord2t/imx766-qsc.bin` at stream start, validates
    3072 bytes, writes sensor registers `0xc800..0xd3ff` in 64-byte chunks,
    and sets `0x32d2` to 1; absent/invalid firmware clears `0x32d2` (QSC off)
    while keeping the normal stream path. `nord2t-camera-qsc` extracts only
    the 3072-byte QSC slice (version `0x2a32`) from the phone's 32768-byte
    persist EEPROM dump via read-only debugfs or a supplied image, validates
    size/layout/version, and renames the firmware file for `off`/`on` A/B
    switching; `device/install-fedora.sh` auto-extracts it non-fatally.
  - Reviewer PASS for `e938bd2..54ce865`. Flashed image `ce86b22a…` (#41) to
    `boot_b` only after updating `imx766.ko` and helper on the phone; archived
    at `tmp/nord2t-work/qsc/iter1/nord2t-boot.img` (rollback #38
    `937dbf68…`).
  - On-phone persist extraction installed 3072 bytes (QSC version 0x03);
    `nord2t-camera-qsc off` / `on` produced the expected `dmesg` transitions
    (`QSC calibration enabled from nord2t/imx766-qsc.bin` and `QSC calibration
    disabled: firmware not found`). Three 1280x720 5-frame `cam -c 2`
    captures ran at 30 fps with no IMX766/I2C errors. An initial 720p
    processed A/B was too coarse to judge subtle QSC changes, so it was
    replaced by full-resolution captures in `tmp/qsc-ab/`: processed
    4092x3072 `cam -c 2 -C120` on/off PNGs (`fullres-qsc-{on,off}.png`) and
    fixed-exposure 4096x3072 10-bit raw on/off/on captures
    (`exposure=1500`, `analogue_gain=14336`, `digital_gain=256`, 8 frames
    each after 2 skipped; raw averages show CFA means within <0.1 LSB of
    ~264, with full-res single-frame and averaged PNGs `raw1-fullres-*` and
    `raw-fullres-*`). Flash channels stayed 0 and the panel stayed on; QSC
    was left enabled.
