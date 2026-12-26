#!/bin/bash
# nord2t-linux · Prova B4: Debian a la partició userdata + kernel b4.
# Ús:  bash prova-b4.sh   (després de bash fes-debian.sh)
# ATENCIÓ: esborra Android (escriu el Debian a userdata). Per tornar a Android:
#   fastboot flash boot_b magisk_patched.img && fastboot -w && fastboot reboot
set -u
cd "$(dirname "$(readlink -f "$0")")" || exit 1
LOG="$PWD/b4-resultat.txt"; : > "$LOG"
say() { echo "[$(date +%T)] $*" | tee -a "$LOG"; }
die() { say "ATURAT: $*"; sudo systemctl start ModemManager 2>/dev/null; exit 1; }

say "=== Prova B4 ==="
sudo -v || exit 1
[ -f debian-sparse.img ] || die "falta debian-sparse.img (executa abans bash fes-debian.sh)"
[ -f b4-boot.img ] || gunzip -k b4-boot.img.gz || die "falta b4-boot.img.gz"
sha256sum -c b4-boot.img.sha256 >>"$LOG" 2>&1 || die "hash de b4-boot.img incorrecte"

if adb devices | grep -q -w device; then
    LVL=$(adb shell dumpsys battery | awk '/ level:/{print $2}' | tr -dc 0-9)
    say "Bateria: ${LVL}%"
    [ -n "$LVL" ] && [ "$LVL" -lt 50 ] && die "bateria per sota del 50%"
    adb reboot bootloader
elif ! fastboot devices | grep -q fastboot; then
    die "no veig el mòbil ni per adb ni per fastboot"
fi
for i in $(seq 1 30); do fastboot devices | grep -q fastboot && break; sleep 2; done
SLOT=$(fastboot getvar current-slot 2>&1 | awk '/current-slot:/{print $2}')
[ "$SLOT" = b ] || die "ranura '$SLOT', esperava b"

echo
read -r -p ">>> Això ESBORRA Android i hi posa el Debian. Escriu SI per continuar: " OK
[ "$OK" = SI ] || die "cancel·lat per l'usuari"

sudo systemctl stop ModemManager
say "Flash del Debian a userdata (uns minuts)..."
fastboot flash userdata debian-sparse.img >>"$LOG" 2>&1 || die "ha fallat el flash de userdata"
say "Flash de b4-boot.img a boot_b..."
fastboot flash boot_b b4-boot.img >>"$LOG" 2>&1 || die "ha fallat el flash de boot_b"
fastboot reboot >>"$LOG" 2>&1

say "Esperant el mòbil per USB (fins a 4 min)..."
OUT="$PWD/b4-consola.raw"; : > "$OUT"
for i in $(seq 1 240); do [ -c /dev/ttyACM0 ] && break; sleep 1; done
[ -c /dev/ttyACM0 ] || die "no ha aparegut cap port USB. Entra a fastboot amb Baixar volum + Engegada i avisa'm"
sudo stty -F /dev/ttyACM0 raw -echo 2>/dev/null
( while true; do [ -c /dev/ttyACM0 ] && sudo cat /dev/ttyACM0 >> "$OUT" 2>/dev/null; sleep 0.5; done ) & LOOP=$!

sleep 45
SER=$(for d in /sys/bus/usb/devices/*; do [ "$(cat $d/idVendor 2>/dev/null)" = 1d6b ] && [ "$(cat $d/idProduct 2>/dev/null)" = 0104 ] && cat $d/serial; done)
say "Dispositiu USB: ${SER:-cap}"
case "$SER" in
  NORD2T-DEBIAN) say "DEBIAN ARRENCAT" ;;
  NORD2T-A0)     say "Ha entrat al rescat (no ha trobat Debian a userdata)" ;;
  *)             say "Estat desconegut" ;;
esac

if [ "$SER" = NORD2T-DEBIAN ]; then
    for i in $(seq 1 30); do ping -c1 -W1 10.15.19.1 >/dev/null 2>&1 && break; sleep 2; done
    if ping -c1 -W1 10.15.19.1 >/dev/null 2>&1; then
        say "XARXA USB OK: el mòbil respon a 10.15.19.1"
        say "Per entrar-hi:  ssh user@10.15.19.1"
    else
        say "No respon a 10.15.19.1. Interfícies del PC:"; ip -br addr | tee -a "$LOG"
    fi
fi
kill $LOOP 2>/dev/null; sudo pkill -x -f "cat /dev/ttyACM0" 2>/dev/null
echo "--- Consola (últimes 200 línies) ---" >> "$LOG"
tr -d '\r' < "$OUT" | grep -a -v '^[[:space:]]*$' | grep -a -v -E "serialno|ogauge" | tail -200 >> "$LOG"
sudo systemctl start ModemManager
say "=== Fi. El mòbil continua amb Debian engegat. Avisa Claude ==="
