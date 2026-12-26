#!/bin/bash
# SPDX-License-Identifier: MIT
# Step 5: from the PC, installs Fedora with GNOME on the phone, next to the base system.
# Can be run again.  Variables: PHONE_USER, SYS_LANG, SYS_KEYBOARD (as in GNOME: us, es+cat...), SYS_TZ
. "$(dirname "$0")/common.sh"
need curl sha256sum ssh
P=$WORK/package; T=$PHONE_USER@$PHONE; V=45-1.4
IMG=Fedora-Container-Base-Generic-$V.aarch64.oci.tar.xz
# From the CHECKSUM file signed by Fedora
SHA=bc6c3b3e132e3ed5eff398112d16fcdca13dc8abd63550f8aad40e882b9617b6
[ -d "$P/modules" ] || die "run step 2 first"
R=$(ssh "$T" uname -r) || die "cannot log in to $T"
[ -d "$P/modules/$R" ] || die "the phone runs kernel $R and the package is for $(ls "$P/modules")"
! ssh "$T" '[ -e /etc/fedora-release ]' || die "the phone is running Fedora: start Debian first (sudo nord2t-boot debian)"

if ! echo "$SHA  $WORK/$IMG" | sha256sum -c --status 2>/dev/null; then
	say "Downloading Fedora $V"
	curl -fL -o "$WORK/$IMG" "https://dl.fedoraproject.org/pub/fedora/linux/releases/${V%-*}/Container/aarch64/images/$IMG"
	echo "$SHA  $WORK/$IMG" | sha256sum -c --quiet || die "the download is damaged: delete $WORK/$IMG and try again"
fi
say "Copying the package"
tar c -C "$P" . -C "$WORK" "$IMG" | ssh "$T" 'rm -rf ~/nord2t-package && mkdir ~/nord2t-package && tar x -C ~/nord2t-package'
say "Installing (it will ask for the phone's password)"
TZ_PC=$(timedatectl show -p Timezone --value 2>/dev/null || echo UTC)
ssh -t "$T" "sudo SYS_LANG='${SYS_LANG:-en_US.UTF-8}' SYS_KEYBOARD='${SYS_KEYBOARD:-us}' SYS_TZ='${SYS_TZ:-$TZ_PC}' bash ~/nord2t-package/device/install-fedora.sh ~/nord2t-package/$IMG"
say "Done. Go on with step 6."
