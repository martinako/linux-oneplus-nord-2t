#!/bin/bash
# SPDX-License-Identifier: MIT
# Step 3: builds the base system, a small Debian for the userdata partition. Fedora is installed from
# it, and it stays as the rescue system. Asks for sudo and for the new user's password.
# Does not touch the phone.  Variables: PHONE_USER (user name on the phone, "user" by default)
. "$(dirname "$0")/common.sh"
cd "$WORK"
SUITE=trixie; IMG=debian.img; MNT=$WORK/debian-mnt; SRC=$REPO/device/rootfs

say "1/6 Tools for this PC (debootstrap, qemu, img2simg)"
sudo apt-get update -q >/dev/null
sudo apt-get install -y debootstrap android-sdk-libsparse-utils e2fsprogs >/dev/null
# The name of the qemu package depends on the Ubuntu version
sudo apt-get install -y qemu-user-static >/dev/null 2>&1 ||
	sudo apt-get install -y qemu-user qemu-user-binfmt >/dev/null || die "could not install qemu for ARM64"
sudo systemctl restart systemd-binfmt 2>/dev/null || true
[ -e /proc/sys/fs/binfmt_misc/qemu-aarch64 ] || die "qemu-aarch64 is not registered in binfmt"

say "2/6 6 GB ext4 image (it grows to the whole partition on first boot)"
rm -f $IMG debian-sparse.img
truncate -s 6G $IMG
mkfs.ext4 -q -F -L nord2t-root $IMG
mkdir -p "$MNT"
sudo mount -o loop $IMG "$MNT"
trap 'sudo umount -R "$MNT" 2>/dev/null || true' EXIT

say "3/6 debootstrap $SUITE arm64 (about 10-20 minutes)"
SCRIPT=/usr/share/debootstrap/scripts/$SUITE
[ -e "$SCRIPT" ] || SCRIPT=/usr/share/debootstrap/scripts/sid
sudo debootstrap --arch=arm64 \
	--include=systemd-sysv,systemd-timesyncd,udev,dbus,openssh-server,sudo,iproute2,iputils-ping,nano,less,ca-certificates,locales,kmod,e2fsprogs \
	$SUITE "$MNT" http://deb.debian.org/debian "$SCRIPT"

say "4/6 Configuration"
CH() { sudo chroot "$MNT" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin LANG=C.UTF-8 "$@"; }
put() { sudo install -D -m "$1" "$SRC/$2" "$MNT/$2"; }
sudo mount --bind /proc "$MNT/proc"; sudo mount --bind /sys "$MNT/sys"; sudo mount --bind /dev "$MNT/dev"
echo nord2t | sudo tee "$MNT/etc/hostname" >/dev/null
printf '127.0.0.1\tlocalhost\n127.0.1.1\tnord2t\n' | sudo tee "$MNT/etc/hosts" >/dev/null
echo 'LABEL=nord2t-root / ext4 defaults,noatime 0 1' | sudo tee "$MNT/etc/fstab" >/dev/null
printf 'deb http://deb.debian.org/debian %s main\ndeb http://deb.debian.org/debian-security %s-security main\n' $SUITE $SUITE | sudo tee "$MNT/etc/apt/sources.list" >/dev/null
put 755 usr/local/sbin/nord2t-usb
put 755 usr/local/sbin/nord2t-boot
put 644 etc/systemd/system/nord2t-usb.service
put 644 etc/systemd/network/50-usb0.network
put 644 etc/sysctl.d/90-nord2t.conf
sudo tee "$MNT/etc/systemd/system/nord2t-resize.service" >/dev/null <<'UNIT'
[Unit]
Description=Nord 2T: grow the file system to the whole userdata partition (once)
ConditionPathExists=!/var/lib/nord2t-resized
[Service]
Type=oneshot
ExecStart=/bin/sh -c 'resize2fs "$(findmnt -no SOURCE /)" && touch /var/lib/nord2t-resized'
[Install]
WantedBy=multi-user.target
UNIT
CH systemctl enable nord2t-usb.service nord2t-resize.service systemd-networkd.service serial-getty@ttyGS0.service ssh.service >/dev/null

say "5/6 User '$PHONE_USER' (with sudo). Choose a password:"
CH useradd -m -s /bin/bash -G sudo "$PHONE_USER" 2>/dev/null || true
until sudo chroot "$MNT" passwd "$PHONE_USER"; do echo "Try again"; done
for k in ~/.ssh/id_ed25519.pub ~/.ssh/id_rsa.pub; do
	if [ -f "$k" ]; then
		sudo install -d -m 700 "$MNT/home/$PHONE_USER/.ssh"
		sudo cp "$k" "$MNT/home/$PHONE_USER/.ssh/authorized_keys"
		CH chown -R "$PHONE_USER:$PHONE_USER" "/home/$PHONE_USER/.ssh"
		say "SSH public key $(basename "$k") copied"
		break
	fi
done
CH apt-get clean
# DNS: the PC (NetworkManager profile "nord2t", shared)
sudo rm -f "$MNT/etc/resolv.conf"; echo "nameserver 10.15.19.2" | sudo tee "$MNT/etc/resolv.conf" >/dev/null

say "6/6 Unmounting and converting to a sparse image for fastboot"
sudo umount -R "$MNT"; trap - EXIT
e2fsck -f -y $IMG >/dev/null || true
img2simg $IMG debian-sparse.img
rm -f $IMG
say "Done: $WORK/debian-sparse.img"
