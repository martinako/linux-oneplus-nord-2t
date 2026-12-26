#!/bin/bash
# Envia una ordre al shell del mòbil per /dev/ttyACM0 i desa la resposta.
# Ús:  bash ordre.sh 'ordre'        → resposta a ordre-sortida.txt (i per pantalla)
cd "$(dirname "$(readlink -f "$0")")" || exit 1
CMD=${1:?indica una ordre entre cometes}
WAIT=${WAIT:-6}
sudo systemctl stop ModemManager 2>/dev/null
[ -c /dev/ttyACM0 ] || { echo "/dev/ttyACM0 no és un port sèrie (mòbil desconnectat o fitxer fals)"; ls -l /dev/ttyACM0 2>&1; exit 1; }
sudo bash -c '
exec 3<>/dev/ttyACM0 || exit 1
stty -F /dev/ttyACM0 raw -echo -echoe -echok -echoctl -echoke
timeout 1 cat <&3 >/dev/null
printf "\003\n" >&3; sleep 0.5; timeout 1 cat <&3 >/dev/null
printf "%s; echo __FI__\n" "$1" >&3
timeout "$2" cat <&3
' _ "$CMD" "$WAIT" | tr -d '\r' | grep -a -v -E "serialno|ogauge" | sed '/__FI__$/q' | tee ordre-sortida.txt
