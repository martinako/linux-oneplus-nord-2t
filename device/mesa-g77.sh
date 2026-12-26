#!/bin/bash
# SPDX-License-Identifier: MIT
# Runs on the phone, as root, inside the Debian base system, after install-fedora.sh (install/6-gpu.sh starts it).
# Builds Fedora's own Mesa with the Mali-G77 added, in a separate system (/var/tmp/mesa-fedora), and puts it
# in front of the one in /fedora, which then stays at that version. To update Mesa later: take the mesa packages
# out of excludepkgs in /fedora/etc/dnf/dnf.conf, update them, and run this again.
# Usage: mesa-g77.sh Fedora-Container-Base-Generic-45-*.aarch64.oci.tar.xz
set -euo pipefail
IMG=$1; F=/fedora; R=/var/tmp/mesa-fedora; OUT=usr/local/lib/nord2t/mesa
CH() { local r=$1; shift; chroot "$r" /usr/bin/env -i PATH=/usr/sbin:/usr/bin HOME=/root LANG=C.UTF-8 "$@"; }
V=$(CH $F rpm -q --qf '%{VERSION}-%{RELEASE}' mesa-dri-drivers); U=${V%%-*}; L=libgallium-$U.so
[ -e "$F/usr/lib64/$L" ] || { echo "Fedora's Mesa has no $L" >&2; exit 1; }
[ "$(df --output=avail -m /var/tmp | tail -1)" -gt 8000 ] || { echo "8 GB of free space needed" >&2; exit 1; }
if [ ! -x $R/usr/bin/dnf ]; then
	T=$(mktemp -d /var/tmp/oci.XXXX); tar xf "$IMG" -C "$T"; mkdir -p $R
	tar xf "$(find "$T/blobs" -type f -size +10M)" -C $R --numeric-owner; rm -rf "$T"
fi
for m in proc dev; do mountpoint -q $R/$m || mount --bind /$m $R/$m; done
trap 'umount $R/dev $R/proc 2>/dev/null || true' EXIT
rm -f $R/etc/resolv.conf; cp -L /etc/resolv.conf $R/etc/resolv.conf
CH $R dnf -y -q install --setopt=install_weak_deps=False dnf5-plugins rpm-build ninja-build
CH $R dnf -y -q --enablerepo=fedora-source,updates-source builddep --setopt=install_weak_deps=False mesa
cat > $R/root/build.sh <<'E'
set -eu
cd /root
if [ ! -d mesa-$U ]; then
	dnf -y -q --enablerepo=fedora-source,updates-source download --source mesa-$V
	rpm -i mesa-$V.src.rpm; tar xf /root/rpmbuild/SOURCES/mesa-$U.tar.xz
fi
cd mesa-$U; M=src/panfrost/model/pan_model.c
grep -q '"G77",    "G77"' $M || sed -i '0,/VALHALL_MODEL(PAN_PROD_ID(9, 0, 1)/s//VALHALL_MODEL(PAN_PROD_ID(9, 0, 0), 0, "G77",    "G77", MODEL_ANISO(ALL),  MODEL_TB_SIZES(16384,  8192),\n                                              MODEL_RATES_X(2, 4, 8,  32,  32, 8)),\n   &/' $M
grep -n -A2 'PAN_PROD_ID(9, 0, 0)' $M
[ -f b/build.ninja ] || meson setup b --prefix=/usr --libdir=lib64 --buildtype=release -Db_ndebug=true \
	-Dplatforms=x11,wayland -Dgallium-drivers=llvmpipe,softpipe,panfrost -Dvulkan-drivers= -Dgallium-va=disabled \
	-Dgallium-rusticl=false -Dgles1=enabled -Dgles2=enabled -Dopengl=true -Dgbm=enabled -Dglx=dri -Degl=enabled \
	-Dglvnd=enabled -Dllvm=enabled -Dshared-llvm=enabled -Dbuild-tests=false -Dvalgrind=disabled -Dlibunwind=disabled -Dlmsensors=disabled
nice ninja -C b -j6 src/gallium/targets/dri/libgallium-$U.so
E
CH $R V="$V" U="$U" sh /root/build.sh
install -D -m 755 "$R/root/mesa-$U/b/src/gallium/targets/dri/$L" "$F/$OUT/$L"
echo "/$OUT" > $F/etc/ld.so.conf.d/00-nord2t-mesa.conf
# A newer Mesa from Fedora would not know the G77: stay on this version until it is built again.
sed -i '/^excludepkgs=/{/mesa/!s/$/,mesa-dri-drivers,mesa-libgbm,mesa-libEGL,mesa-libGL,mesa-filesystem,mesa-vulkan-drivers/}' $F/etc/dnf/dnf.conf
CH $F ldconfig; CH $F ldconfig -p | grep "$L"
if CH $F ldd "/$OUT/$L" | grep 'not found'; then exit 1; fi
echo "DONE. $R can now be deleted"
