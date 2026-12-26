#!/bin/bash
# nord2t-linux · B4: crea al PC la imatge del Debian (ARM64) per a la partició userdata del Nord 2T.
# Ús:  bash fes-debian.sh        (des de ~/claude/nord2t; demana la contrasenya de sudo i la del nou usuari)
# Resultat: debian-sparse.img (llest per a `fastboot flash userdata`).
# No toca el mòbil.
set -eu
cd "$(dirname "$(readlink -f "$0")")"
SUITE=${SUITE:-trixie}
USR=${USR:-user}
IMG=debian.img
MNT=$PWD/debian-mnt
say() { echo "[$(date +%T)] $*"; }

say "1/6 Eines del PC (debootstrap, qemu, img2simg)"
sudo apt-get update -q >/dev/null
sudo apt-get install -y debootstrap android-sdk-libsparse-utils e2fsprogs >/dev/null
# El nom del paquet de qemu canvia segons la versió d'Ubuntu
sudo apt-get install -y qemu-user-static >/dev/null 2>&1 ||
    sudo apt-get install -y qemu-user qemu-user-binfmt >/dev/null ||
    { echo "No he pogut instal·lar qemu per a ARM64"; exit 1; }
sudo systemctl restart systemd-binfmt 2>/dev/null || true
[ -e /proc/sys/fs/binfmt_misc/qemu-aarch64 ] || { echo "qemu-aarch64 no està registrat a binfmt"; ls /proc/sys/fs/binfmt_misc; exit 1; }

say "2/6 Imatge ext4 de 6 GB (s'amplia sola a tota la partició al primer arrencada)"
rm -f $IMG debian-sparse.img
truncate -s 6G $IMG
mkfs.ext4 -q -F -L nord2t-root $IMG
mkdir -p "$MNT"
sudo mount -o loop $IMG "$MNT"
trap 'sudo umount -R "$MNT" 2>/dev/null || true' EXIT

say "3/6 debootstrap $SUITE arm64 (uns 10-20 minuts)"
SCRIPT=/usr/share/debootstrap/scripts/$SUITE
[ -e "$SCRIPT" ] || SCRIPT=/usr/share/debootstrap/scripts/sid
sudo debootstrap --arch=arm64 \
    --include=systemd-sysv,udev,dbus,openssh-server,sudo,iproute2,iputils-ping,nano,less,ca-certificates,locales,kmod,e2fsprogs \
    $SUITE "$MNT" http://deb.debian.org/debian "$SCRIPT"

say "4/6 Configuració"
CH() { sudo chroot "$MNT" /usr/bin/env -i PATH=/usr/sbin:/usr/bin:/sbin:/bin LANG=C.UTF-8 "$@"; }
sudo mount --bind /proc "$MNT/proc"; sudo mount --bind /sys "$MNT/sys"; sudo mount --bind /dev "$MNT/dev"
echo nord2t | sudo tee "$MNT/etc/hostname" >/dev/null
printf '127.0.0.1\tlocalhost\n127.0.1.1\tnord2t\n' | sudo tee "$MNT/etc/hosts" >/dev/null
echo 'LABEL=nord2t-root / ext4 defaults,noatime 0 1' | sudo tee "$MNT/etc/fstab" >/dev/null
printf 'deb http://deb.debian.org/debian %s main\ndeb http://deb.debian.org/debian-security %s-security main\n' $SUITE $SUITE | sudo tee "$MNT/etc/apt/sources.list" >/dev/null
CH apt-get install -y systemd-networkd >/dev/null 2>&1 || true   # paquet separat a les versions noves

# Gadget USB: xarxa (ECM) + consola sèrie (ACM)
sudo tee "$MNT/usr/local/sbin/nord2t-usb" >/dev/null <<'GADGET'
#!/bin/sh
G=/sys/kernel/config/usb_gadget/nord2t
mountpoint -q /sys/kernel/config || mount -t configfs none /sys/kernel/config
[ -d $G ] && exit 0
mkdir -p $G/strings/0x409 $G/configs/c.1/strings/0x409
echo 0x1d6b > $G/idVendor; echo 0x0104 > $G/idProduct
echo NORD2T-DEBIAN > $G/strings/0x409/serialnumber
echo nord2t-linux > $G/strings/0x409/manufacturer
echo "Nord 2T Debian" > $G/strings/0x409/product
echo "ecm+acm" > $G/configs/c.1/strings/0x409/configuration
mkdir -p $G/functions/ecm.usb0 $G/functions/acm.gs0
echo 02:4e:32:54:00:01 > $G/functions/ecm.usb0/dev_addr
echo 02:4e:32:54:00:02 > $G/functions/ecm.usb0/host_addr
ln -s $G/functions/ecm.usb0 $G/configs/c.1/
ln -s $G/functions/acm.gs0 $G/configs/c.1/
ls /sys/class/udc | head -1 > $G/UDC
GADGET
sudo chmod 755 "$MNT/usr/local/sbin/nord2t-usb"
sudo tee "$MNT/etc/systemd/system/nord2t-usb.service" >/dev/null <<'UNIT'
[Unit]
Description=Nord 2T USB gadget (ECM + ACM)
DefaultDependencies=no
After=sys-kernel-config.mount
Before=network-pre.target
Wants=network-pre.target
[Service]
Type=oneshot
RemainAfterExit=yes
ExecStart=/usr/local/sbin/nord2t-usb
[Install]
WantedBy=sysinit.target
UNIT
sudo mkdir -p "$MNT/etc/systemd/network"
sudo tee "$MNT/etc/systemd/network/50-usb0.network" >/dev/null <<'NET'
[Match]
Name=usb0
[Network]
Address=10.15.19.1/24
DHCPServer=yes
[DHCPServer]
PoolOffset=10
PoolSize=10
EmitDNS=no
EmitRouter=no
NET
sudo tee "$MNT/etc/systemd/system/nord2t-resize.service" >/dev/null <<'UNIT'
[Unit]
Description=Amplia el sistema de fitxers a tota la partició userdata (un sol cop)
ConditionPathExists=!/var/lib/nord2t-resized
[Service]
Type=oneshot
ExecStart=/bin/sh -c 'resize2fs "$(findmnt -no SOURCE /)" && touch /var/lib/nord2t-resized'
[Install]
WantedBy=multi-user.target
UNIT
CH systemctl enable nord2t-usb.service nord2t-resize.service systemd-networkd.service serial-getty@ttyGS0.service ssh.service >/dev/null

say "5/6 Usuari '$USR' (amb sudo). Tria'n la contrasenya:"
CH useradd -m -s /bin/bash -G sudo "$USR" 2>/dev/null || true
until sudo chroot "$MNT" passwd "$USR"; do echo "Torna-ho a provar"; done
for k in ~/.ssh/id_ed25519.pub ~/.ssh/id_rsa.pub; do
    if [ -f "$k" ]; then
        sudo install -d -m 700 "$MNT/home/$USR/.ssh"
        sudo cp "$k" "$MNT/home/$USR/.ssh/authorized_keys"
        CH chown -R "$USR:$USR" "/home/$USR/.ssh"
        say "Clau SSH $(basename "$k") copiada"
        break
    fi
done
CH apt-get clean

say "6/6 Desmuntant i convertint a imatge sparse per a fastboot"
sudo umount -R "$MNT"; trap - EXIT
e2fsck -f -y $IMG >/dev/null || true
img2simg $IMG debian-sparse.img
rm -f $IMG
ls -la debian-sparse.img
say "Fet. Següent pas: bash prova-b4.sh"
