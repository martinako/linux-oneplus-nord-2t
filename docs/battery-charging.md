# Battery and charging

Two cells in series: 8.4 V is normal, 8.876 V is the manufacturer's maximum. Design capacity 4500 mAh for one cell (2 x 2250 mAh).

## How it works

- **Fuel gauge**: TI BQ28Z610 at `0x55`, on GPIO 124/125 as a bit-banged bus. Mainline driver, read-only: `/sys/class/power_supply/bq28z610-0`.
- **Charger**: MP2650 at `0x5c`, on GPIO 126/127. **It has no driver, on purpose.** It keeps the settings that LK leaves:

| Setting | Value |
|---|---|
| Input current | 900 mA |
| Charging current | **300 mA** |
| End of charge | 200 mA |
| Voltage | 4.3625 V per cell (8.725 V), below the maximum |
| Charges again | below 8.525 V |

It is slow, and it stops by itself.

## Consumption without a cable

| | mA (at about 8 V) | Hours, estimated |
|---|---|---|
| Screen on | 278 on average | about 7 |
| Video | up to 371 | about 5 |
| Screen off, not suspended | 200-230 | about 9 |
| Suspended | about 90 (one night: 85 % to 55 % in 6 h 20 min) | about 21 |

From a battery with 88 % of its capacity and 1290 cycles. The first 40 minutes of use gave these numbers; heavier use drained it in less.

## Problems and solutions

- **`Not charging` at 81-87 %** looked like a failure and is the normal end of charge.
- With the cable connected the gauge reads about 0 mA at full charge, so consumption can only be measured unplugged. `nord2t-battery-log` writes a line per minute to `/var/log/nord2t-battery.csv`. Its `usb` column is not reliable.

## How to check

```sh
grep . /sys/class/power_supply/bq28z610-0/{capacity,status,voltage_now,current_now,temp}
```

## What is left

- Faster charging. It means writing to the charger and watching voltage and temperature from Linux. **A mistake here is a fire hazard.** Charging has only been measured from a PC's USB port.
