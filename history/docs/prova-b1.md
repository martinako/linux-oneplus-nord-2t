# Prova B1 · Kernel modern (MT6891-Mainline 7.3.3) al Nord 2T

**Objectiu**: primera arrencada d'un kernel Linux modern al Nord 2T amb el mateix `/init` i shell d'A0.1. Si apareix el shell, `uname -r` ha de dir `7.3.3-nord2t-b1+`.

Imatge `b1-boot.img`, SHA-256 `fbfdfaf3bfbe6e7111881edae9fce40585877c909badb751e779839ac6cc1d29`. Kernel compilat amb Ubuntu clang 18.1.3 + LLD, `Image.gz` de 5 392 630 bytes. Scripts: `b/build.sh` (`STAGE=b1`) i `b/pack.py`.

## Què hi ha a la imatge

| Peça | Origen |
|---|---|
| Kernel | `MT6891-Mainline/linux@d3657cd` (branca `7.3.3-mt6893-oplus-op6893`) + `b/0001-op6893-21881-nord2t-b1.patch` (a l'historial de git; ara `b/0001-op6893-21881-nord2t.patch`, acumulatiu) |
| Placa | `b/mt6893-op6893-21881-boot.dts`: placa op6893 compartida, sense pantalla, tàctil, GPU, Wi-Fi ni Bluetooth |
| Initramfs | integrat al kernel: `a0/init.c` (A0.1) + BusyBox |
| DTB per al LK, capçalera, DTBO | **de fàbrica**, sense canvis (`b/pack.py` ho comprova) |
| Ramdisk extern | cpio buit |
| Configuració | `op6893_boot_defconfig` + `ARM64_OP6893_21881=y`, `LOCALVERSION=-nord2t-b1` |

El kernel combina el FDT que li passa el LK (memòria i `reserved-memory`) amb la DTB de la placa integrada. Exigeix la reserva pstore `0x48090000`/`0xe0000`, que ja s'ha comprovat a la unitat.

## Què és diferent respecte d'A0.1 (i pot fallar)

1. **El LK d'OnePlus amb un kernel de 7.3.** Només s'ha provat amb el LK de realme (20615). [H]
2. **Rellotges i alimentació.** La placa compartida confia en el que deixa encès el LK. [P]
3. **USB.** El nom del controlador canvia (MTU3 de mainline). `/init` agafa el primer de `/sys/class/udc`.
4. **`rb` (reinici a fastboot).** Depèn del valor `mode-bootloader = <3>` del 21651. Si no és correcte, el telèfon reiniciarà normalment, entrarà de nou a B1 i tornarà a obrir el shell. En aquest cas, entra a fastboot amb els botons.
5. **`panic=0`.** Si el kernel fa *panic*, el telèfon **es queda aturat** en lloc de reiniciar. No és perillós: força l'apagada amb els botons.

## Procediment

Igual que A0.1, amb `b1-boot.img`:

```bash
cd ~/nord2t
gunzip -k b1-boot.img.gz && sha256sum -c b1-boot.img.sha256
adb reboot bootloader
fastboot getvar current-slot        # b
fastboot flash boot_b b1-boot.img
fastboot reboot
```

Segona finestra: `watch -n1 'lsusb | grep -E "1d6b:0104|22d9"'`. Quan surti `1d6b:0104`:

```bash
# finestra 1
sudo stty -F /dev/ttyACM0 raw -echo; sudo cat /dev/ttyACM0
# finestra 2
echo 'uname -a; cat /proc/device-tree/model; free; ls /sys/class/udc' | sudo tee /dev/ttyACM0
```

Espera **3 minuts** com a màxim. Abans, `sudo systemctl stop ModemManager` (sondeja el port i embolica el shell).

## Interpretació

| Què veus | Què vol dir |
|---|---|
| `1d6b:0104` i `uname` amb `7.3.3-nord2t-b1` | **Èxit**: Linux modern al Nord 2T. |
| `1d6b:0104` però sense text | El kernel i `/init` funcionen. Prova d'enviar un `echo` en blanc. |
| No surt res de USB en 3 min | El kernel no arriba a l'USB. Cal tornar a Android i llegir pstore. |
| Torna a Android sol | El LK ha rebutjat la imatge, o un *watchdog* l'ha reiniciat. Cal llegir `bootreason` i pstore. |

## Tornar enrere i recollir proves

Forçar l'apagada si cal (mantenir Engegada + Pujar volum ~10 s), entrar a fastboot amb Baixar volum + Engegada, i:

```bash
fastboot flash boot_b magisk_patched.img
fastboot reboot
adb shell getprop ro.boot.bootreason
adb shell "su -c 'ls -la /sys/fs/pstore; cat /sys/fs/pstore/console-ramoops-0' " > ~/nord2t/b1-pstore.txt
```

Envia `b1-pstore.txt`. Si conté dades úniques, es taparan abans de pujar res al repositori.
