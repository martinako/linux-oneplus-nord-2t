# CPU

Four Cortex-A78 and four Cortex-A55.

> [!CAUTION]
> Do not raise the 2600 MHz limit or remove `guard_fn()`. Without it, the four A78 cores reached 100 °C in seconds and the phone shut down.

## How it works

`kernel/modules/nord2t_cpu.c` is a cpufreq driver for the A78 cores, with sequence, registers and voltages taken from the vendor code. The A55 cores stay at the 1791 MHz that LK sets.

| MHz | Voltage (V) | | MHz | Voltage (V) |
|---|---|---|---|---|
| 730 (LK) | 0.650 | | 2200 | 0.981 |
| 1162 | 0.750 | | 2354 | 1.000 |
| 1451 | 0.8125 | | 2507 | 1.031 |
| 1740 | 0.869 | | 2600 | 1.050 |
| 1985 | 0.925 | | | |

- For each speed, the **highest** voltage of the vendor's tables is used.
- The module only starts if it finds the exact state that LK leaves, and restores it when unloaded or on reboot.
- **Thermal guard**: at high speed it reads the temperature every 50 ms. 65 °C → 2200 MHz, 78 °C → 1740, 88 °C → 1162. The kernel's own throttling starts at 72 °C.
- **CCI** (shared cache and path to RAM): 1400 MHz instead of 800. Going higher gains almost nothing.
- **Idle**: PSCI states `cpuoff` and `clusteroff`, with the vendor's values. They start disabled (patch 0012), and `nord2t-cpu` enables them.

## Problems and solutions

- **Everything was slow.** LK leaves the A78 cores at 730 MHz.
- **Overheating at 2600 MHz.** The guard came from this. With it: four cores at full load for 14 s, 77 °C at most; 55 s of mixed load, 82 °C and no errors.
- **Long, heavy work is now a little slower** than with a plain 2200 MHz limit (6.3 against 7.2 passes per second), because the guard keeps it cooler: that limit let it reach 91 °C. The high speeds are for short bursts, which is what a desktop does.

## How to check

```sh
cat /sys/devices/system/cpu/cpufreq/policy4/{scaling_cur_freq,stats/time_in_state}
grep . /sys/devices/system/cpu/cpu4/cpuidle/state*/usage
sudo bash tools/cpu-test.sh        # 40 s of verified work; stops at 88 °C
```

If there is no `policy4`, the safety fuse blew: `sudo rm /var/lib/nord2t-cpu.intent` and reboot.

## What is left

- Speeds for the A55 cores.
- A proper driver instead of a board-specific module.
