# Wi-Fi

MediaTek MT6635 (`conninfra` + `wlan_drv_gen4m`, the vendor driver as ported by MT6891-Mainline).

## How it works

1. The kernel leaves the chip off. `nord2t-wifi.service` writes the calibration to `/dev/wmtWifi` (`WR-BUF:NVRAM` + 6144 bytes, **in a single write**) and then a `1`.
2. The driver loads its [firmware](firmware.md) and `wlan0` appears.
3. The service changes the MAC address and sets it back (see below).
4. NetworkManager takes over `wlan0`. The USB network belongs to `systemd-networkd`.

## Problems and solutions

- **Kernel panic at boot**, in `mtk_conninfra_probe`. Without `CONFIG_ARM64_OP6893_CONN_PREFLIGHT` the driver misreads the PMIC wrapper. `CFG80211_WEXT` must be off: it clashes with the driver.
- **`probe failed, reason:3`.** The calibration was missing. The one used here is the manufacturer's default for this board, `stWifiCfgDefault_21881`, taken from `libcustom_nvram.so` in the OTA. It holds nothing unique to a phone.
- **Setting a country froze the system.** Deadlock on RTNL: cfg80211 calls the driver's notifier with the lock held, and the driver asks for it again. Patch 0007 ignores the hint and keeps the world domain.
- **It associated but never finished the key exchange.** The replies arrived at a MAC address different from the one of `wlan0`. Setting the address again makes both match. Where they diverge inside the driver was not looked into.
- **DNS only worked with the cable.** Use `systemd-resolved`, with one DNS server per interface.

## How to check

```sh
systemctl status nord2t-wifi
nmcli device wifi list
```

## What is left

- A country setting that works, for the channels and power allowed in each place. **The world domain is conservative on purpose.**
- Whether your phone's own calibration (`nvdata`, private) gives a better signal than the default one.
