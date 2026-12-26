#!/bin/sh
# Construeix el kernel de la via B (MT6891-Mainline + placa 21881) i la imatge boot.
# STAGE=b1|b2|b3 (per defecte b3). El pedaç és acumulatiu; cada etapa afegeix opcions de configuració.
# Requisits (Ubuntu): git clang lld llvm flex bison bc libssl-dev libelf-dev python3
# Ús: STAGE=b3 sh build.sh /camí/a/boot-de-fabrica.img /camí/a/init /camí/a/busybox
set -eu
STOCK=$1; INIT=$2; BUSYBOX=$3
HERE=$(cd "$(dirname "$0")" && pwd)
STAGE=${STAGE:-b3}
W=${W:-$PWD/$STAGE-work}
mkdir -p "$W"

[ -d "$W/linux" ] || git clone --depth 1 -b 7.3.3-mt6893-oplus-op6893 \
    https://github.com/MT6891-Mainline/linux.git "$W/linux"
git -C "$W/linux" rev-parse HEAD   # provat amb d3657cd7bbeb18322d29a3575829aa8271882fb9
git -C "$W/linux" apply --check "$HERE/0001-op6893-21881-nord2t.patch" 2>/dev/null &&
    git -C "$W/linux" apply "$HERE/0001-op6893-21881-nord2t.patch"

cp "$INIT" "$W/init"; cp "$BUSYBOX" "$W/busybox"
sed "s#/home/claude/bN#$W#g" "$HERE/initramfs.list" > "$W/initramfs.list"

make -C "$W/linux" -s ARCH=arm64 LLVM=1 O="$W/out" op6893_boot_defconfig
"$W/linux/scripts/config" --file "$W/out/.config" -e ARM64_OP6893_21881 \
    --set-str LOCALVERSION "-nord2t-$STAGE" --set-str INITRAMFS_SOURCE "$W/initramfs.list"
[ "$STAGE" = b1 ] || "$W/linux/scripts/config" --file "$W/out/.config" \
    -e I2C_GPIO -e BATTERY_BQ27XXX -e BATTERY_BQ27XXX_I2C
make -C "$W/linux" -s ARCH=arm64 LLVM=1 O="$W/out" olddefconfig
make -C "$W/linux" ARCH=arm64 LLVM=1 O="$W/out" -j"$(nproc)" Image.gz

[ -d "$W/mkbootimg" ] || git clone --depth 1 https://github.com/LineageOS/android_system_tools_mkbootimg.git "$W/mkbootimg"
[ -d "$W/avb" ] || git clone --depth 1 https://github.com/LineageOS/android_external_avb.git "$W/avb"
python3 "$HERE/pack.py" "$STOCK" "$W/out/arch/arm64/boot/Image.gz" "$W/$STAGE-boot.img" "$W/mkbootimg" "$W/avb"
