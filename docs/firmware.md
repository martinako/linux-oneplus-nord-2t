# Files from the manufacturer

Linux needs ten files that belong to MediaTek, Awinic and OnePlus. **They are not in this repository and must not be added to it.**
`install/1-extract.sh` takes them from the official OTA `CPH2399_14.0.0.3102(EX01)`, MD5 `a0bc55bb8b50fd1deb468365a5a7d168`.

| File | Used by | Where it is in the OTA |
|---|---|---|
| `boot.img` | Header and DTB of our boot image. Also needed to go back to Android | `boot` partition |
| `soc3_0_*_1a_1_hdr.bin` (5 files) | Wi-Fi and Bluetooth (MT6635) | `vendor`: `firmware/` |
| `WIFI_RAM_CODE_soc3_0_1a_1.bin` | Wi-Fi | `vendor`: `firmware/` |
| `conninfra.cfg` | Wi-Fi and Bluetooth | `vendor`: `firmware/` |
| `WIFI` | Wi-Fi: default calibration for board 21881 | `vendor`: 6144 bytes inside `lib64/libcustom_nvram.so` |
| `aw882xx_acf.bin` | Speakers: amplifier tuning | `odm`: `firmware/` |

On the phone they go to `/lib/firmware`, except `WIFI`, which goes to `/lib/firmware/mediatek/mt6893`.

- **Do not share your `nord2t-boot.img`** either: it carries the stock DTB and two of these files.
- None of them is unique to a phone. The script does not read `nvram`, `nvdata` or any other private partition.
- `regulatory.db` is free, and comes from Debian's `wireless-regdb`.
