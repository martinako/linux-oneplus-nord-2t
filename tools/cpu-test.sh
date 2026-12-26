#!/bin/bash
# SPDX-License-Identifier: MIT
# Run on the phone, as root: 40 s of verified work (gzip + sha256) on the four big cores.
# Prints speed and temperature. Stops at 88 °C.
P=/sys/devices/system/cpu/cpufreq/policy4; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
for z in /sys/class/thermal/thermal_zone*; do [ "$(cat "$z/type")" = cpu-big-thermal ] && Z=$z/temp; done
[ -n "$Z" ] && [ -d $P ] || { echo "no nord2t_cpu module" >&2; exit 1; }
head -c 12M /dev/urandom | base64 > "$W/d"; H=$(sha256sum < "$W/d"); END=$((SECONDS+40))
for c in 4 5 6 7; do
	( while [ $SECONDS -lt $END ] && [ ! -e "$W/stop" ]; do
		[ "$(taskset -c $c sh -c "gzip -1 < $W/d | gzip -d | sha256sum")" = "$H" ] || echo x >> "$W/bad"
	done ) &
done
max=0; i=0
while [ $SECONDS -lt $END ] && [ ! -e "$W/stop" ]; do
	t=$(cat "$Z"); [ "$t" -gt $max ] && max=$t
	[ "$t" -lt 88000 ] || { touch "$W/stop"; echo "88 °C: stopped"; }
	[ $((i++ % 16)) != 0 ] || echo "  $(($(cat $P/scaling_cur_freq)/1000)) MHz $((t/1000)) °C"
	sleep 0.25
done
wait
echo "errors: $(cat "$W/bad" 2>/dev/null | wc -l), highest: $((max/1000)) °C"
