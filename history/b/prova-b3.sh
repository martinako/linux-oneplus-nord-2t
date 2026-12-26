#!/bin/bash
# nord2t-linux · Prova B3 automàtica (pantalla amb el kernel 7.3.3)
# Ús:  bash prova-b3.sh   (des de la carpeta de treball, p. ex. ~/claude/nord2t)
# Requisits: mòbil a Android amb depuració USB, endollat directament al PC,
#            b3-boot.img.gz, b3-boot.img.sha256 i magisk_patched.img a la mateixa carpeta que aquest script.
# Resultat:  b3-resultat.txt a la mateixa carpeta (sense números de sèrie).
set -u
cd "$(dirname "$(readlink -f "$0")")" || exit 1
LOG="$PWD/b3-resultat.txt"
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

say "=== Prova B3 ==="
sudo -v || exit 1
[ -f magisk_patched.img ] || die "falta magisk_patched.img"
[ -f b3-boot.img ] || gunzip -k b3-boot.img.gz || die "no puc descomprimir b3-boot.img.gz"
sha256sum -c b3-boot.img.sha256 >>"$LOG" 2>&1 || die "el hash de b3-boot.img no coincideix"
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
say "Fastboot OK, ranura b. Flash de b3-boot.img..."
fastboot flash boot_b b3-boot.img >>"$LOG" 2>&1 || die "ha fallat el flash"
fastboot reboot >>"$LOG" 2>&1

say "Esperant el nostre Linux (1d6b:0104), fins a 3 min..."
for i in $(seq 1 90); do lsusb | grep -q 1d6b:0104 && [ -e $TTY ] && break; sleep 2; done
if ! lsusb | grep -q 1d6b:0104; then
    say "El Linux no ha aparegut. Si el mòbil està penjat: Engegada + Pujar volum 10 s, després Baixar volum + Engegada per entrar a fastboot."
    restore; exit 1
fi
sleep 15   # el gadget es reinicia un cop als ~13 s
say "Linux en marxa. Llegint la bateria..."

OUT="$PWD/b3-consola.raw"
: > "$OUT"
sudo stty -F $TTY raw -echo
sudo cat $TTY >> "$OUT" &
send() { printf '%s\n' "$1" | sudo tee $TTY >/dev/null; }
printf '\003\n' | sudo tee $TTY >/dev/null; sleep 1
send 'uname -r; ls /sys/class/power_supply; echo FI-INFO'
sleep 3
BADV=0
send 'uname -r; cat /proc/fb; ls /sys/class/graphics; dmesg | grep -i -E "fbkick|simple-framebuffer|simplefb|fb0|Console: switching" | tail -12; echo FI-FB'
sleep 4
send 'cd /sys/class/power_supply/*; for f in status capacity voltage_now current_now temp; do echo B2 $f=$(cat $f); done; cd /'
sleep 3
T=$(grep -a "B2 temp=" $OUT | tail -1 | cut -d= -f2 | tr -dc 0-9-)
[ -n "$T" ] && [ "$T" -gt 450 ] && { BADV=1; say "TEMPERATURA ALTA: aturo"; }
if [ $BADV = 0 ]; then
    echo
    echo ">>> MIRA LA PANTALLA DEL MÒBIL. Què hi veus? (logo d'OnePlus congelat, text de Linux, negre...)"
    read -r -p ">>> Escriu-ho i prem Enter: " A1
    say "Pantalla (abans del patró): $A1"
    send 'mknod /dev/fb0 c $(tr : " " < /sys/class/graphics/fb0/dev) 2>/dev/null; head -c 4000000 /dev/urandom > /dev/fb0; echo FI-PATRO'
    sleep 3
    echo ">>> Ara hauria d'aparèixer soroll de colors (com una TV sense senyal) a la part de dalt."
    read -r -p ">>> Què hi veus ara? Escriu-ho i prem Enter: " A2
    say "Pantalla (després del patró): $A2"
fi
send 'rb'
sleep 2
sudo pkill -x -f "cat $TTY" 2>/dev/null
echo "--- Sortida de la consola ---" >> "$LOG"
tr -d '\r' < $OUT | grep -a -v '^[[:space:]]*$' >> "$LOG"

restore
[ $BADV = 1 ] && say "ATENCIÓ: s'ha superat un llindar de seguretat."
say "=== Fi. Envia el fitxer $LOG a Claude ==="
