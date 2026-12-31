#!/bin/bash
# SPDX-License-Identifier: MIT
# Build patched libcamera 0.7.2 simple IPA + core library for the IMX355,
# IMX766 and IMX615 and install them over Fedora's files (originals backed up in
# /usr/local/lib/nord2t/libcamera-orig/).
#
# Patches:
#  - libcamera-sensors.patch: CameraSensorHelper and static property support
#    for the IMX355 (linear 1024/(1024-code) gain matching mainline imx355.c,
#    64 black level, rear 90-degree mounting defaults), IMX766 (linear
#    16384/(16384-code) gain matching sensor register 0x0204, 64 black level,
#    rear defaults) and IMX615 (vendor gain units 64..4096 mapped linearly as
#    gain / 64, 64 black level, front 90-degree mounting defaults). Includes
#    pixel sizes, test patterns and delays; the simple pipeline reports
#    Orientation::Rotate90 via PipeWire/GStreamer orientation metadata so
#    clients rotate the raw upside-down sensor view correctly.
#  - libcamera-mtk-pipeline.patch: MT6893 simple pipeline and CPU ISP support:
#    convert CAMSV RAW10 output (out_mode=1 MediaTek LSB-first packing or
#    out_mode=2 16-bit left-aligned) to 8-bit rows with light edge-preserving
#    denoise; run sensors at 30 fps with a larger VBLANK for low-light
#    exposure; reload live tuning overrides and live AE controls
#    (ae_max_exposure_us, ae_target_msv) from /run/nord2t/camera-tune.conf;
#    select the sensor's SENINF internal route before negotiation/streaming;
#    cancel pending requests and disconnect bufferReady on stream stop; and
#    expose each stream's native maximum size in StreamFormats::sizes().
#  - libcamera-mtk-gpu-debayer.patch: support the MT6893 CAMSV out_mode=2
#    left-aligned 16-bit RAW10 input in the EGL/GPU debayer (two-channel RG
#    texture + shader decode), add a second-pass GPU edge-preserving denoise
#    matching the CPU pass, fix SwStatsCpu for the left-aligned samples, share
#    live tuning overrides between the CPU and GPU debayer paths, snap GPU
#    debayer sampling to exact input texel centres/steps so scaled output
#    rows/columns on texel boundaries cannot mix Bayer parity (seen as two pink
#    lines on IMX766), and add an optional dlopen hook for the Nord 2T GPU ISP
#    shared library (libnord2t-isp.so) plus analogue gain in DebayerParams;
#    missing/failing plugins fall back to the built-in pass.
#  - libcamera-simple-ipa.patch: Nord 2T simple IPA features: standard
#    libcamera AF/lens controls with a cheap per-frame contrast FoM and a
#    bounded coarse/fine contrast AF scan (IMX766/AK7377, range 508..3528);
#    clipping-aware grey-world AWB using unclipped colour sums from
#    SwIspStats with bounded temporal gain smoothing.
#
# Also builds the standalone Nord 2T GPU ISP library
# /usr/local/lib/nord2t/libnord2t-isp.so from nord2t-isp.cpp (GLES2/EGL only).
#
# The patched modules are unsigned, so libcamera runs the simple IPA in its
# isolated soft_ipa_proxy worker; that is supported and works on Fedora 45.
# Run as root on the phone after the runtime/build packages are installed.
set -euo pipefail

PATCH_DIR=/usr/local/lib/nord2t
PATCHES=("$PATCH_DIR/libcamera-sensors.patch"
	"$PATCH_DIR/libcamera-mtk-pipeline.patch"
	"$PATCH_DIR/libcamera-mtk-gpu-debayer.patch"
	"$PATCH_DIR/libcamera-simple-ipa.patch")
IPA=/usr/lib64/libcamera/ipa/ipa_soft_simple.so
LIB=/usr/lib64/libcamera.so.0.7.2
PROXY=/usr/libexec/libcamera/soft_ipa_proxy
BACKUP=/usr/local/lib/nord2t/libcamera-orig
URL=https://github.com/libcamera-org/libcamera/archive/refs/tags/v0.7.2.tar.gz
SHA256=edc431e93c5a4030480a0784300486507662fa0bce910e203a5643861828528f
ISP_SRC="$PATCH_DIR/nord2t-isp.cpp"
ISP_HDR="$PATCH_DIR/nord2t-isp.h"
ISP_LIB="$PATCH_DIR/libnord2t-isp.so"
STAMP="$PATCH_DIR/libcamera-built.sha256"

build_isp_lib() {
	if [ ! -f "$ISP_SRC" ] || [ ! -f "$ISP_HDR" ]; then
		echo "missing Nord 2T ISP sources in $PATCH_DIR" >&2
		return 1
	fi
	if [ -f "$ISP_LIB" ] && [ "$ISP_LIB" -nt "$ISP_SRC" ] &&
	   [ "$ISP_LIB" -nt "$ISP_HDR" ]; then
		return 0
	fi
	g++ -std=c++17 -O2 -Wall -Wextra -shared -fPIC \
		-o "$ISP_LIB.tmp" "$ISP_SRC" -lGLESv2 -lEGL
	chmod 755 "$ISP_LIB.tmp"
	mv -f "$ISP_LIB.tmp" "$ISP_LIB"
	echo "Installed $ISP_LIB"
}

if [ "$(id -u)" != 0 ]; then
	echo "run as root" >&2
	exit 1
fi
for p in "${PATCHES[@]}"; do
	if [ ! -f "$p" ]; then
		echo "missing patch: $p" >&2
		exit 1
	fi
done
PATCH_HASH=$(cat "${PATCHES[@]}" | sha256sum | cut -d' ' -f1)
if [ -f "$IPA" ] && grep -a -q 'CameraSensorHelperImx355' "$IPA" &&
   grep -a -q 'CameraSensorHelperImx766' "$IPA" &&
   grep -a -q 'CameraSensorHelperImx615' "$IPA" &&
   [ -f "$LIB" ] && grep -a -q 'Using default rotation 90 degrees for imx355' "$LIB" &&
   grep -a -q 'Using default rotation 90 degrees for imx766' "$LIB" &&
   grep -a -q 'Using default rotation 90 degrees for imx615' "$LIB" &&
   grep -a -q 'MediaTek RAW10 conversion enabled (per-line, denoise v8)' "$LIB" &&
   grep -a -q 'Loaded camera tuning overrides from' "$LIB" &&
   grep -a -q 'Set route on' "$LIB" &&
   grep -a -q 'Cancelling incomplete frame request' "$LIB" &&
   grep -a -q 'MediaTek RAW10 GPU debayer enabled' "$LIB" &&
   grep -a -q 'MediaTek RAW10 GPU denoise enabled' "$LIB" &&
   grep -a -q 'Stopping stream: disconnected bufferReady before ISP stop' "$LIB" &&
   grep -a -q 'GPU debayer samples snapped to input texel centres' "$LIB" &&
   grep -a -q 'Contrast AF focus metering enabled v3' "$LIB" &&
   grep -a -q 'Including native range maximum' "$LIB" &&
   grep -a -q 'Contrast AF started' "$IPA" &&
   grep -a -q 'setLensPosition' "$PROXY" &&
   grep -a -q 'Low-light exposure (30 fps v4): vblank' "$IPA" &&
   grep -a -q 'Nord 2T AE max exposure cap' "$IPA" &&
   grep -a -q 'EGL_CLIENT_APIS' "$LIB" &&
   grep -a -q 'Loaded Nord 2T GPU ISP library' "$LIB" &&
   grep -a -q 'raw R/B:' "$IPA" &&
   [ -f "$STAMP" ] && [ "$(cat "$STAMP" 2>/dev/null)" = "$PATCH_HASH" ] &&
   ! readelf -d "$LIB" 2>/dev/null | grep -qE 'RPATH|RUNPATH'; then
	build_isp_lib
	echo "IMX355/IMX766/IMX615 libcamera patches already installed"
	exit 0
fi

S=$(mktemp -d /var/tmp/libcamera-nord2t.XXXXXX)
trap 'rm -rf "$S"' EXIT

if [ -n "${LIBCAMERA_TARBALL:-}" ] && [ -f "$LIBCAMERA_TARBALL" ]; then
	cp "$LIBCAMERA_TARBALL" "$S/libcamera.tar.gz"
else
	curl -fsSL "$URL" -o "$S/libcamera.tar.gz"
fi
echo "$SHA256  $S/libcamera.tar.gz" | sha256sum -c --quiet
tar xzf "$S/libcamera.tar.gz" -C "$S"
SRC="$S/libcamera-0.7.2"
[ -d "$SRC" ] || { echo "source directory not found" >&2; exit 1; }
for p in "${PATCHES[@]}"; do
	patch -d "$SRC" -p1 --forward < "$p"
done

meson setup "$S/build" "$SRC" \
	-Dprefix=/usr -Dlibdir=lib64 \
	-Dpipelines=simple -Dipas=simple \
	-Dcam=disabled -Dqcam=disabled -Dgstreamer=disabled -Dpycamera=disabled \
	-Dv4l2=disabled -Dudev=disabled -Dtest=false -Dtracing=disabled \
	-Ddocumentation=disabled -Dlibdw=disabled -Dlibunwind=disabled \
	-Dsoftisp-gpu=enabled -Dapps-output-dng=disabled -Dlc-compliance=disabled \
	-Doptimization=2 -Ddebug=false \
	> /dev/null
ninja -C "$S/build" -j"$(nproc)" \
	src/ipa/simple/ipa_soft_simple.so \
	src/libcamera/libcamera.so.0.7.2 \
	src/libcamera/proxy/worker/soft_ipa_proxy > /dev/null

# meson install strips the build-tree RUNPATH from libcamera.so; without that
# libcamera thinks it still runs from the build tree and fails to find the
# installed IPA proxy workers. Install into a staging root and copy just the
# two files we ship.
if ! DESTDIR="$S/stage" meson install -C "$S/build" --no-rebuild > "$S/install.log" 2>&1; then
	cat "$S/install.log" >&2
	exit 1
fi
BUILT_IPA="$S/stage/usr/lib64/libcamera/ipa/ipa_soft_simple.so"
BUILT_LIB="$S/stage/usr/lib64/libcamera.so.0.7.2"
BUILT_PROXY="$S/stage/usr/libexec/libcamera/soft_ipa_proxy"
[ -f "$BUILT_IPA" ] && [ -f "$BUILT_LIB" ] && [ -f "$BUILT_PROXY" ] || {
	echo "staged libcamera files not found" >&2
	exit 1
}
strip --strip-unneeded "$BUILT_IPA"
strip --strip-unneeded "$BUILT_LIB"
strip --strip-unneeded "$BUILT_PROXY"
mkdir -p "$BACKUP"
cp -n "$IPA" "$BACKUP/ipa_soft_simple.so" 2>/dev/null || true
if [ -f "$IPA.sign" ]; then
	cp -n "$IPA.sign" "$BACKUP/ipa_soft_simple.so.sign" 2>/dev/null || true
fi
cp -n "$LIB" "$BACKUP/libcamera.so.0.7.2" 2>/dev/null || true
cp -n "$PROXY" "$BACKUP/soft_ipa_proxy" 2>/dev/null || true
install -m 755 "$BUILT_IPA" "$IPA"
install -m 755 "$BUILT_LIB" "$LIB"
install -m 755 "$BUILT_PROXY" "$PROXY"
printf '%s\n' "$PATCH_HASH" > "$STAMP"
build_isp_lib
echo "Installed patched $IPA, $LIB and $PROXY (originals backed up in $BACKUP)"
