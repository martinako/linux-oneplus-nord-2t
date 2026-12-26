#!/bin/bash
# SPDX-License-Identifier: MIT
# Step 4: ERASES the phone and writes the base system (userdata) and the kernel (boot of the active slot).
. "$(dirname "$0")/common.sh"
need fastboot adb nmcli
cd "$WORK"; [ -f nord2t-boot.img ] && [ -f debian-sparse.img ] || die "steps 2 and 3 come first"

if adb get-state >/dev/null 2>&1; then
	m=$(adb shell getprop ro.product.model | tr -d '\r'); v=$(adb shell getprop ro.build.display.id | tr -d '\r')
	b=$(adb shell dumpsys battery | awk '/ level:/{print $2}' | tr -dc 0-9)
	say "Phone: $m, $v, battery $b %"
	[ "$m" = CPH2399 ] || die "this has only been tested on the CPH2399"
	[[ $v == *14.0.0.3102* ]] || die "firmware .3102 has to be installed"
	[ "${b:-0}" -ge 50 ] || die "charge it above 50 %"
	adb reboot bootloader
elif [ "${1:-}" != --no-check ]; then
	die "connect the phone with Android running and USB debugging on. If it no longer has Android: $0 --no-check"
fi
for _ in $(seq 60); do fastboot devices | grep -q fastboot && break; sleep 1; done
S=$(fastboot getvar current-slot 2>&1 | awk '/^current-slot:/{print $2}' | tr -d '\r')
U=$(fastboot getvar unlocked 2>&1 | awk '/^unlocked:/{print $2}' | tr -d '\r')
[[ $S == [ab] ]] || die "no phone in fastboot mode"
[ "$U" != no ] || die "the bootloader is locked"
[ "$S" = b ] || say "Warning: the active slot is «$S». Only «b» has been tested."

echo; echo "This ERASES THE WHOLE phone: Android will no longer start, and its photos and data are lost."
read -r -p "Type ERASE to go on: " ok; [ "$ok" = ERASE ] || die "cancelled, nothing was touched"
say "Writing the base system (a few minutes, do not unplug the cable)"
fastboot flash userdata debian-sparse.img
fastboot flash "boot_$S" nord2t-boot.img
fastboot reboot

# Internet for the phone over USB, shared by the PC. To undo: nmcli con delete nord2t
nmcli -t con show nord2t >/dev/null 2>&1 ||
	nmcli con add type ethernet con-name nord2t ifname enx024e32540002 ipv4.method shared ipv4.addresses 10.15.19.2/24 ipv6.method link-local >/dev/null
say "Waiting for the phone (up to 3 minutes)"
for _ in $(seq 90); do ping -c1 -W1 "$PHONE" >/dev/null 2>&1 && { say "The phone answers at $PHONE. Go on with step 5."; exit 0; }; sleep 1; done
die "no answer. See «If something goes wrong» in GUIDE.md"
