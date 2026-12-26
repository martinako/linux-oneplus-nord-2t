#!/bin/bash
# nord2t-linux · Prova B2 automàtica (lectura de la bateria amb el kernel 7.3.3)
# Ús:  bash prova-b2.sh   (des de la carpeta de treball, p. ex. ~/claude/nord2t)
# Requisits: mòbil a Android amb depuració USB, endollat directament al PC,
#            b2-boot.img.gz, b2-boot.img.sha256 i magisk_patched.img a la mateixa carpeta que aquest script.
# Resultat:  b2-resultat.txt a la mateixa carpeta (sense números de sèrie).
set -u
cd "$(dirname "$(readlink -f "$0")")" || exit 1
LOG="$PWD/b2-resultat.txt"
TTY=/dev/ttyACM0
: > "$LOG"
say() { echo "[$(date +%T)] $*" | tee -a "$LOG"; }
die() { say "ATURAT: $*"; sudo systemctl start ModemManager 2>/dev/null; exit 1; }

restore() {
    say "Restauració: esperant fastboot..."
    for i in $(seq 1 90); do fastboot devices | grep -q fastboot && break; sleep 2; done
    fastboot devices | grep -q fastboot || die "no hi ha fastboot: entra-hi amb Baixar volum + Engegada i executa: fastboot flash boot_b magisk_patched.img && fastboot reboot"
    [ "$(fastboot getvar current-slot 2>&1 | awk '/current-slot:/{print $2}')" = b ] || die "la ranura no és b; no restauro res"
    fastboot flash boot_b magisk_patched.img >>"$LOG" 2>&1 || die "ha fallat el flash de restauració (no reiniciïs; avisa'm)"
    fastboot reboot >>"$LOG" 2>&1
    sudo systemctl start ModemManager
    say "Restaurat: Android i Magisk tornaran a arrencar."
}

say "=== Prova B2 ==="
sudo -v || exit 1
[ -f magisk_patched.img ] || die "falta magisk_patched.img"
[ -f b2-boot.img ] || gunzip -k b2-boot.img.gz || die "no puc descomprimir b2-boot.img.gz"
sha256sum -c b2-boot.img.sha256 >>"$LOG" 2>&1 || die "el hash de b2-boot.img no coincideix"
say "Hash OK"

adb devices | grep -q -w device || die "adb no veu el mòbil (desbloqueja'l i accepta la depuració USB)"
BAT=$(adb shell dumpsys battery | grep -E "level|voltage|temperature|status" | tr -s ' ' | tr '\n' ';')
say "Android (referència): $BAT"
LVL=$(adb shell dumpsys battery | awk '/ level:/{print $2}' | tr -dc 0-9)
[ -n "$LVL" ] && [ "$LVL" -lt 50 ] && die "bateria al ${LVL}%: carrega-la fins al 50% com a mínim abans de la prova"

sudo systemctl stop ModemManager
adb reboot bootloader
for i in $(seq 1 30); do fastboot devices | grep -q fastboot && break; sleep 2; done
SLOT=$(fastboot getvar current-slot 2>&1 | awk '/current-slot:/{print $2}')
[ "$SLOT" = b ] || die "ranura '$SLOT', esperava b"
say "Fastboot OK, ranura b. Flash de b2-boot.img..."
fastboot flash boot_b b2-boot.img >>"$LOG" 2>&1 || die "ha fallat el flash"
fastboot reboot >>"$LOG" 2>&1

say "Esperant el nostre Linux (1d6b:0104), fins a 3 min..."
for i in $(seq 1 90); do lsusb | grep -q 1d6b:0104 && [ -c $TTY ] && break; sleep 2; done
if ! lsusb | grep -q 1d6b:0104; then
    say "El Linux no ha aparegut. Si el mòbil està penjat: Engegada + Pujar volum 10 s, després Baixar volum + Engegada per entrar a fastboot."
    restore; exit 1
fi
sleep 15   # el gadget es reinicia un cop als ~13 s
say "Linux en marxa. Llegint la bateria..."

OUT="$PWD/b2-consola.raw"
: > "$OUT"
sudo stty -F $TTY raw -echo
sudo cat $TTY >> "$OUT" &
send() { [ -c $TTY ] && printf '%s\n' "$1" | sudo tee $TTY >/dev/null; }
[ -c $TTY ] && printf '\003\n' | sudo tee $TTY >/dev/null; sleep 1
send 'uname -r; ls /sys/class/power_supply; echo FI-INFO'
sleep 3
BADV=0
for n in 1 2 3; do
    send 'cd /sys/class/power_supply/*; for f in status capacity voltage_now current_now temp; do echo B2 $f=$(cat $f); done; cd /; echo FI-'$n
    sleep 4
    T=$(grep -a "B2 temp=" $OUT | tail -1 | cut -d= -f2 | tr -dc 0-9-)
    V=$(grep -a "B2 voltage_now=" $OUT | tail -1 | cut -d= -f2 | tr -dc 0-9)
    say "Lectura $n: temp=${T:-?} voltage_now=${V:-?}"
    if [ -n "$T" ] && [ "$T" -gt 450 ]; then BADV=1; say "TEMPERATURA ALTA: aturo"; break; fi
    if [ -n "$V" ] && [ "$V" -gt 8900000 ]; then BADV=1; say "TENSIÓ ALTA: aturo"; break; fi
    [ $n -lt 3 ] && sleep 56
done
send 'dmesg | grep -i -E "bq27|bq28|i2c-gpio|power_supply" | tail -15; echo FI-DMESG'
sleep 3
send 'rb'
sleep 2
sudo pkill -x -f "cat $TTY" 2>/dev/null
echo "--- Sortida de la consola ---" >> "$LOG"
tr -d '\r' < $OUT | grep -a -v '^[[:space:]]*$' >> "$LOG"

restore
[ $BADV = 1 ] && say "ATENCIÓ: s'ha superat un llindar de seguretat."
say "=== Fi. Envia el fitxer $LOG a Claude ==="
