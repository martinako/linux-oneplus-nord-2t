#!/bin/bash
# SPDX-License-Identifier: MIT
# Step 1: takes the stock boot.img and the manufacturer's files that Linux needs out of the official OTA.
# Does not touch the phone.  Usage: bash 1-extract.sh /path/to/ota.zip
. "$(dirname "$0")/common.sh"
OTA=${1:-}; [ -f "$OTA" ] || die "give the path to the CPH2399_14.0.0.3102(EX01) OTA zip"
MD5=a0bc55bb8b50fd1deb468365a5a7d168
need payload-dumper-go fsck.erofs python3 md5sum
F=$WORK/stock; mkdir -p "$F" "$WORK/ota"

say "Checking the OTA"
[ "$(md5sum < "$OTA" | cut -d' ' -f1)" = $MD5 ] || die "this is not the European .3102 OTA that this was tested with"
say "Extracting boot, vendor and odm (needs about 4 GB)"
payload-dumper-go -p boot,vendor,odm -o "$WORK/ota" "$OTA" > "$WORK/ota/log.txt" 2>&1 || die "see $WORK/ota/log.txt"
cp "$WORK/ota/boot.img" "$F/boot.img"
for p in vendor odm; do
	rm -rf "${WORK:?}/ota/$p"
	fsck.erofs --extract="$WORK/ota/$p" --no-preserve "$WORK/ota/$p.img" >/dev/null || die "cannot open $p.img"
done
V=$WORK/ota/vendor
cp "$V"/firmware/{conninfra.cfg,WIFI_RAM_CODE_soc3_0_1a_1.bin} "$V"/firmware/soc3_0_*_1a_1_hdr.bin "$WORK/ota/odm/firmware/aw882xx_acf.bin" "$F/"
python3 "$REPO/install/extract-calibration.py" "$V/lib64/libcustom_nvram.so" "$F/WIFI"
[ "$(find "$F" -type f | wc -l)" = 10 ] || die "expected 10 files in $F"
rm -rf "$WORK/ota"
say "Done: $F"
