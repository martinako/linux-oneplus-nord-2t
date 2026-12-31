#!/bin/bash
# SPDX-License-Identifier: MIT
# Runs on the phone, as root, inside the Debian base system (install/5-fedora.sh starts it).
# Installs Fedora with GNOME in /fedora. It can be run again, also to update the kernel modules or our files.
# It does not change which system starts: that is nord2t-boot.
# Usage: install-fedora.sh Fedora-Container-Base-Generic-45-*.aarch64.oci.tar.xz
set -euo pipefail
F=/fedora; IMG=${1:-}
SYS_LANG=${SYS_LANG:-en_US.UTF-8}; SYS_KEYBOARD=${SYS_KEYBOARD:-us}; SYS_TZ=${SYS_TZ:-UTC}
P=$(cd "$(dirname "$0")/.." && pwd)   # the package made by install/2-build.sh
[ "$(id -u)" = 0 ] && [ -f /etc/debian_version ] || { echo "run it as root inside the Debian base system" >&2; exit 1; }
U=$(getent passwd 1000 | cut -d: -f1); [ -n "$U" ] || { echo "there is no user 1000" >&2; exit 1; }
[ "$(df --output=avail -m / | tail -1)" -gt 12000 ] || { echo "12 GB of free space needed" >&2; exit 1; }

if [ ! -x $F/usr/bin/dnf ]; then
	echo "== Base system"
	command -v xz >/dev/null && command -v python3 >/dev/null ||
		{ apt-get update -q; apt-get install -y -q --no-install-recommends xz-utils python3; }
	T=$(mktemp -d /var/tmp/oci.XXXX); tar xf "$IMG" -C "$T"
	layer=$(python3 - "$T" <<'E'
import json,sys
t=sys.argv[1]; b=lambda d:t+'/blobs/'+d.replace(':','/')
m=json.load(open(b(json.load(open(t+'/index.json'))['manifests'][0]['digest'])))
assert len(m['layers'])==1; print(b(m['layers'][0]['digest']))
E
)
	mkdir -p $F; tar xf "$layer" -C $F --numeric-owner; rm -rf "$T"
fi

for m in proc sys dev dev/pts; do mountpoint -q $F/$m || mount --bind /$m $F/$m; done
trap 'umount $F/dev/pts $F/dev $F/sys $F/proc 2>/dev/null || true' EXIT
CH() { chroot $F /usr/bin/env -i PATH=/usr/sbin:/usr/bin HOME=/root LANG=C.UTF-8 "$@"; }
rm -f $F/etc/resolv.conf; cp -L /etc/resolv.conf $F/etc/resolv.conf

echo "== Packages"
l=${SYS_LANG%%_*}
# The kernel is ours. mesa-g77.sh also holds Mesa back.
grep -q '^excludepkgs' $F/etc/dnf/dnf.conf || echo 'excludepkgs=kernel,kernel-core,kernel-modules*' >> $F/etc/dnf/dnf.conf
CH dnf -y -q upgrade
CH rpm -q --quiet gdm firefox zram-generator || CH dnf -y install --setopt=install_weak_deps=False \
	systemd systemd-pam systemd-networkd systemd-resolved systemd-udev kmod e2fsprogs iproute iputils procps-ng shadow-utils sudo openssh-server \
	nano less which findutils tar gzip "langpacks-$l" "glibc-langpack-$l" glibc-langpack-en \
	gnome-shell gdm dbus-daemon gnome-session gnome-control-center gnome-bluetooth ibus switcheroo-control gnome-shell-extension-dash-to-dock gnome-extensions-app gnome-settings-daemon nautilus ptyxis gnome-text-editor loupe \
	gnome-calculator gnome-system-monitor gnome-software gnome-tweaks gnome-keyring gvfs xdg-desktop-portal-gnome xdg-user-dirs-gtk \
	gnome-backgrounds adwaita-fonts-all google-noto-sans-fonts google-noto-emoji-fonts \
	firefox flatpak mesa-dri-drivers mesa-libEGL mesa-libGL mesa-libgbm glx-utils xorg-x11-server-Xwayland \
	pipewire pipewire-alsa pipewire-pulseaudio wireplumber rtkit alsa-utils \
	bluez NetworkManager NetworkManager-wifi wpa_supplicant wireless-regdb iw \
	power-profiles-daemon upower python3 fastfetch zram-generator
CH rpm -q --quiet libcamera libcamera-ipa libcamera-tools pipewire-plugin-libcamera v4l-utils \
	snapshot gstreamer1 gstreamer1-plugins-base gstreamer1-plugins-good pipewire-gstreamer \
	gcc gcc-c++ meson ninja-build libyaml-devel mesa-libEGL-devel python3-jinja2 python3-pyyaml python3-ply patch curl ||
	CH dnf -y install --setopt=install_weak_deps=False \
	libcamera libcamera-ipa libcamera-tools pipewire-plugin-libcamera v4l-utils \
	snapshot gstreamer1 gstreamer1-plugins-base gstreamer1-plugins-good pipewire-gstreamer \
	gcc gcc-c++ meson ninja-build libyaml-devel mesa-libEGL-devel python3-jinja2 python3-pyyaml python3-ply patch curl

echo "== Hardware: modules, firmware, scripts and services"
# tar and not cp: in Fedora /usr/local/sbin is a link
tar c -C "$P/device/rootfs" --owner=0 --group=0 --mode=go-w . | tar x -C $F --keep-directory-symlink --no-overwrite-dir
mkdir -p $F/mnt/debian $F/lib/firmware/mediatek/mt6893 $F/usr/local/lib/nord2t
for f in "$P"/firmware/*; do [ "${f##*/}" = WIFI ] || install -m 644 "$f" $F/lib/firmware/; done
install -m 600 "$P/firmware/WIFI" $F/lib/firmware/mediatek/mt6893/WIFI
cp -r --no-preserve=ownership "$P"/modules/* $F/usr/local/lib/nord2t/
# Optional per-unit IMX766 QSC calibration, extracted from this phone's persist
# partition into a firmware file (never part of the repo/package).
if [ -x $F/usr/local/bin/nord2t-camera-qsc ] &&
	$F/usr/local/bin/nord2t-camera-qsc --root "$F" install; then
	echo "== IMX766 QSC calibration installed from phone persist"
else
	echo "== IMX766 QSC calibration not installed (optional)"
fi
# In Debian, only the CPU speed (with its thermal guard), so that building Mesa does not take forever
install -m 755 $F/usr/local/sbin/nord2t-{cpu,boot} /usr/local/sbin/
install -m 644 $F/etc/systemd/system/nord2t-cpu.service /etc/systemd/system/
mkdir -p /usr/local/lib/nord2t; cp -r --no-preserve=ownership "$P"/modules/* /usr/local/lib/nord2t/
systemctl daemon-reload; systemctl enable -q --now nord2t-cpu.service || true

echo "== libcamera IMX355/IMX766/IMX615 helper"
CH /usr/local/lib/nord2t/build-libcamera-ipa.sh

echo "== Language, keyboard, time and user"
cp /etc/hosts $F/etc/hosts
echo "LANG=$SYS_LANG" > $F/etc/locale.conf
[ ! -e "$F/usr/share/zoneinfo/$SYS_TZ" ] || ln -sf "../usr/share/zoneinfo/$SYS_TZ" $F/etc/localtime
for d in local gdm; do printf "[org/gnome/desktop/input-sources]\nsources=[('xkb', '%s')]\n" "$SYS_KEYBOARD" > $F/etc/dconf/db/$d.d/51-keyboard; done
CH dconf update
[ ! -e $F/etc/selinux/config ] || sed -i 's/^SELINUX=.*/SELINUX=disabled/' $F/etc/selinux/config
# The same user, password and /home as in Debian
CH getent passwd "$U" >/dev/null || CH useradd -M -u 1000 -G wheel -s /bin/bash "$U"
CH usermod -aG video "$U"
getent shadow "$U" | cut -d: -f1,2 | CH chpasswd -e
cp -a /etc/ssh/ssh_host_* $F/etc/ssh/; chown root:root $F/etc/ssh/ssh_host_*; chmod 600 $F/etc/ssh/ssh_host_*_key
# With a key installed, passwords are no longer needed over the network
if [ -s "/home/$U/.ssh/authorized_keys" ]; then
	printf 'PasswordAuthentication no\nKbdInteractiveAuthentication no\n' | tee /etc/ssh/sshd_config.d/10-nord2t.conf > $F/etc/ssh/sshd_config.d/10-nord2t.conf
fi

echo "== Services"
CH systemctl set-default graphical.target
CH systemctl enable -q nord2t-{usb,wifi,screen,bluetooth,audio,graphics,graphics-ok,cpu,vibrate,camera,fedora-ok}.service nord2t-battery-log.timer \
	NetworkManager bluetooth gdm sshd systemd-networkd systemd-resolved serial-getty@ttyGS0
CH systemctl disable -q systemd-networkd-wait-online NetworkManager-wait-online || true
# nord2t-screen suspends the phone; the usual way hangs it
CH systemctl mask -q sleep.target suspend.target hibernate.target hybrid-sleep.target systemd-firstboot
: > $F/etc/machine-id; ln -sf ../run/systemd/resolve/stub-resolv.conf $F/etc/resolv.conf
sync; echo DONE
