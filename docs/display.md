# Display

Samsung AMS643YE05 AMOLED, 1080x2400, 60 Hz, DSI **command mode**: the panel has its own memory and only shows what it is sent.

## How it works

LK leaves the whole path configured. There is no real display driver: `op6893-fbkick` (from MT6891-Mainline, extended in patch 0003) keeps LK's setup and triggers frames.

- **Frames on demand.** The panel signals tearing effect (TE) at 59.8 Hz. A frame is sent on that signal, only if something changed. When still, one frame per second.
- **Three buffers.** LK reserves `0x1df0000` bytes at `0x76e10000`, exactly enough for three images. `simpledrm` (patch 0004) draws in one that is neither visible nor queued, and `fbkick` switches the address between two transfers.
- **Backlight** in `/sys/class/backlight/panel` (0-2047), with DCS commands. `bl_power` turns the panel off (4) and on (0).

| Parameter in `/sys/module/op6893_fbkick/parameters` | Default | Meaning |
|---|---|---|
| `te_sync` | Y | Send on the TE signal |
| `idle_skip` | Y | Send nothing when nothing changes |
| `period_ms` | 33 (`nord2t-graphics` sets 16) | Rhythm if TE is lost for 100 ms |

## Problems and solutions

- **The system hung as soon as the panel was refreshed.** The generic `fbkick` path rewrites layer addresses, sends DCS commands and restarts the DSI. The register values that LK leaves here are those of board 21651, whose path only repeats the trigger. With that path, no hang. Which of the operations was to blame was not isolated.
- **Yellow "Orange State" text over everything.** LK leaves it as layer 1 of the full overlays. It is disabled, but only if the layout is exactly the expected one.
- **Lines and tearing in anything that moves.** Two causes: drawing in the buffer being sent (solved with the three buffers), and sending every 16.00 ms to a panel that repaints every 16.72 ms (solved with TE). The transfer takes 10.1 ms and the panel starts reading 5.7 ms after TE, so it always reads behind the write.
- **The screen froze after hours, with the system alive.** OVL had data and nothing downstream accepted it. Resetting OVL, RDMA, DSC, DSI and mutex did not help (1052 attempts). The cause was **POSTMASK**, the rounded corners: LK leaves them fetching a mask from memory that it does not reserve. The registers were showing ARM64 instructions. Setting them to relay mode unfroze the screen on the spot; it is now done at boot.
- **Recovery.** `fbkick_recover` still exists for other stalls: it logs the state of each block and resets the path after about half a second. It recovered 4 of 4 provoked stalls.

## How to check

```sh
cat /sys/devices/platform/fbkick/stats   # frames, restarts, stuck, flips, te
sudo dmesg | grep -E 'fbkick|stall'
```

`restarts` and `stuck` should be 0. With the picture still, `frames` grows by about 1 per second; in motion, by 60.

## What is left

- A real DRM driver for the display (mode setting, planes). This one depends on LK's setup.
- 90 Hz: the panel supports it in Android; not tried.
