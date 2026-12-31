#!/bin/bash
# SPDX-License-Identifier: MIT
# Step 2: builds the kernel, its modules and the boot image. Does not touch the phone.
# Variables: JOBS (default: every core)
. "$(dirname "$0")/common.sh"
need git clang ld.lld llvm-objcopy make flex bison bc python3 curl xz dpkg-deb aarch64-linux-gnu-gcc
F=$WORK/stock; [ -f "$F/boot.img" ] || die "run step 1 first"
K=$REPO/kernel; L=$WORK/linux; O=$WORK/out; I=$WORK/initramfs; P=$WORK/package
COMMIT=d3657cd7bbeb18322d29a3575829aa8271882fb9
M=(make -C "$L" ARCH=arm64 LLVM=1 O="$O"); JOBS=${JOBS:-$(nproc)}

fetch() { # repository URL, commit, folder
	[ -d "$3/.git" ] || git init -q "$3"
	[ "$(git -C "$3" rev-parse -q --verify HEAD || true)" = "$2" ] && return
	git -C "$3" fetch -q --depth 1 "$1" "$2"; git -C "$3" checkout -q FETCH_HEAD
}
deb() { # Debian package, architecture -> unpacked in $WORK/deb/<package>
	local D=$WORK/deb B=https://deb.debian.org/debian f h
	[ -d "$D/$1" ] && return; mkdir -p "$D"
	read -r f h < <(curl -sfL "$B/dists/trixie/main/binary-$2/Packages.xz" | xz -d |
		awk -v p="$1" '/^Package: /{k=($2==p)} k&&/^Filename: /{f=$2} k&&/^SHA256: /{h=$2} END{print f, h}')
	[ -n "$h" ] || die "Debian has no $1"
	curl -sfL "$B/$f" -o "$D/$1.deb"; echo "$h  $D/$1.deb" | sha256sum -c --quiet
	dpkg-deb -x "$D/$1.deb" "$D/$1"
}

say "Fetching the sources"
fetch https://github.com/MT6891-Mainline/linux.git $COMMIT "$L"
fetch https://github.com/LineageOS/android_system_tools_mkbootimg.git 808ecd09666ffe0ff5800f02af693abce56eb395 "$WORK/mkbootimg"
fetch https://github.com/LineageOS/android_external_avb.git 01ecfc9c3df4fbe3e785185742f3313252e70a18 "$WORK/avb"
SUM=$(cat "$K"/patches/* | sha256sum)
if [ "$(cat "$WORK/patches.sha256" 2>/dev/null)" != "$SUM" ]; then
	git -C "$L" reset -q --hard $COMMIT; git -C "$L" clean -qfd
	while read -r p; do git -C "$L" apply "$K/patches/$p"; done < "$K/patches/series"
	sh "$K/fetch-aw882xx.sh" "$L"
	echo "$SUM" > "$WORK/patches.sha256"
fi

say "Preparing the initramfs"
deb busybox-static arm64; deb wireless-regdb all
mkdir -p "$I"
aarch64-linux-gnu-gcc -static -O2 -w -o "$I/rescue" "$K/initramfs/rescue.c"
cp "$(find "$WORK/deb/busybox-static" -path '*/bin/busybox')" "$I/busybox"
cp "$K/initramfs/init" "$F/conninfra.cfg" "$F/aw882xx_acf.bin" "$I/"
cp "$(find "$WORK/deb/wireless-regdb" -name regulatory.db-upstream)" "$I/regulatory.db"
cp "$(find "$WORK/deb/wireless-regdb" -name regulatory.db.p7s-upstream)" "$I/regulatory.db.p7s"
sed "s#@DIR@#$I#; /^#/d" "$K/initramfs/initramfs.list" > "$I/initramfs.list"

say "Building the kernel with $JOBS jobs"
mkdir -p "$O"; cp "$K/config" "$O/.config"
"$L/scripts/config" --file "$O/.config" --set-str INITRAMFS_SOURCE "$I/initramfs.list"
"${M[@]}" -s olddefconfig
# make does not notice when the embedded device tree changes
rm -f "$O"/arch/arm64/kernel/op6893-embed.dtb "$O"/arch/arm64/kernel/op6893-dtb.o
"${M[@]}" -j"$JOBS" Image.gz modules > "$WORK/kernel.log" 2>&1 || die "see $WORK/kernel.log"
cp "$O/arch/arm64/boot/Image.gz" "$WORK/Image.gz"; cp "$O/System.map" "$WORK/System.map"
R=$(cat "$O/include/config/kernel.release"); D=$P/modules/$R
rm -rf "$P"; mkdir -p "$D/gpu" "$P/firmware"

say "CPU speed and vibration modules"
for m in nord2t_cpu nord2t_haptic nord2t_fan53870; do
	d=$WORK/modules/$m; mkdir -p "$d"
	cp "$K/modules/$m.c" "$d/"; echo "obj-m := $m.o" > "$d/Makefile"
	"${M[@]}" -s M="$d" modules
	cp "$d/$m.ko" "$D/"
done

# Kconfig does not allow SIMPLEDRM=m together with FB_SIMPLE=y in one image:
# the display modules come from a second pass, with the same kernel.
say "GPU and display modules (second pass)"
"$L/scripts/config" --file "$O/.config" -m DRM_SIMPLEDRM -d DRM_FBDEV_EMULATION
"${M[@]}" -s olddefconfig
"${M[@]}" -j"$JOBS" modules > "$WORK/modules.log" 2>&1 || die "see $WORK/modules.log"
cmp -s "$WORK/System.map" "$O/System.map" || die "the second pass changed the kernel: the modules would not fit"
G=$O/drivers/gpu/drm
cp "$G"/{drm,drm_panel_orientation_quirks,drm_shmem_helper,drm_kms_helper}.ko "$G/panfrost/panfrost.ko" \
	"$G/scheduler/gpu-sched.ko" "$G"/sysfb/{drm_sysfb_helper,simpledrm}.ko "$D/gpu/"

say "Camera modules"
cp "$O/drivers/media/i2c/imx355.ko" \
	"$O/drivers/media/i2c/imx766.ko" \
	"$O/drivers/media/i2c/imx615.ko" \
	"$O/drivers/media/i2c/ak7375.ko" \
	"$O/drivers/media/platform/mediatek/isp/mtk-seninf.ko" \
	"$O/drivers/media/platform/mediatek/isp/mtk-camsv.ko" \
	"$O/drivers/media/common/videobuf2/videobuf2-common.ko" \
	"$O/drivers/media/common/videobuf2/videobuf2-memops.ko" \
	"$O/drivers/media/common/videobuf2/videobuf2-v4l2.ko" \
	"$O/drivers/media/common/videobuf2/videobuf2-dma-contig.ko" \
	"$O/drivers/media/v4l2-core/v4l2-cci.ko" "$D/"

say "Package for the phone ($R)"
for f in "$F"/*; do [ "${f##*/}" = boot.img ] || cp "$f" "$P/firmware/"; done
cp -r "$REPO/device" "$P/"
python3 "$K/pack.py" "$F/boot.img" "$WORK/Image.gz" "$WORK/nord2t-boot.img" "$WORK/mkbootimg" "$WORK/avb"
say "Done: $WORK/nord2t-boot.img"
