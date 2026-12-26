# Bluetooth

The same MT6635 chip, over BTIF. Bluetooth 5.3, classic and low energy.

## How it works

The vendor driver powered the chip on while the kernel was starting, before its firmware was within reach. With patch 0008 it waits for user space:

```sh
echo 1 > /sys/module/bt_drv_6893/parameters/hci_start
```

`nord2t-bluetooth.service` does it 10 s after Wi-Fi and checks that the SMP channel exists.

## Problems and solutions

- **Wi-Fi could join no network** (`ASSOC-REJECT status_code=16`) if Bluetooth started right after it, not even after turning Bluetooth off. With 10 s in between it works. The exact cause is not known; shared calibration is a hypothesis.
- **A low-energy mouse connected but did not move the pointer.** `bluetoothctl` said `Paired: yes`, `Bonded: no`, and the kernel `security requested but not available`: the L2CAP list lacked SMP (`0x0006`). It is sometimes missing at boot. Turning the adapter off and on creates it, and the service does so up to three times.
- **GNOME's switch did nothing.** It needs `CONFIG_RFKILL`.
- Harmless: `irq_set_irq_wake` warnings when the adapter is turned off, and `ERROR NO MEM` at start.

## How to check

```sh
journalctl -b -u nord2t-bluetooth      # "SMP ready"
bluetoothctl show
```

A mouse has been used daily, and a classic speaker pairs.

## What is left

- Nobody has confirmed sound quality over Bluetooth, or tested calls and microphones.
