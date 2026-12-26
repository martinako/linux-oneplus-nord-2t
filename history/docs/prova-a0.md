# Prova A0 · Kernel de fàbrica + `/init` propi

**Objectiu**: demostrar que el LK del Nord 2T accepta una imatge `boot` amb un ramdisk propi, i que **el nostre** `/init` s'executa. És el primer pas abans de compilar un kernel propi (A1) o d'adaptar MT6891-Mainline (via B).

## Què hi ha a la imatge

| Peça | Origen | Verificació |
|---|---|---|
| Kernel 4.19.191+ | `boot.img` de fàbrica `.3102`, sense canvis | idèntic byte a byte (`a0/build.py` ho comprova) |
| DTB | `boot.img` de fàbrica `.3102`, sense canvis | idèntic byte a byte |
| Capçalera v2 (adreces, cmdline, pedaç) | còpia exacta de la de fàbrica | mateixos paràmetres |
| Ramdisk | nou: `/init` estàtic (`a0/init.c`) + `dev`, `proc`, `sys` | cpio newc, gzip (el kernel té `RD_GZIP=y`) |
| Capçalera AVB | `avbtool add_hash_footer --algorithm NONE`, 64 MiB | com les imatges que ja arrenquen desbloquejades |

Imatge resultant: `a0-boot.img`, SHA-256 `6f9b26d4185f890ea5b552e1f16c0ee5653f88585e6e3de73c2a9167a5e9f187`.

### Què fa `/init`

1. Munta `proc`, `sysfs`, `configfs` i un `tmpfs` a `/dev` (el kernel de fàbrica **no** té `DEVTMPFS`, així que crea els nodes a mà).
2. Escriu `NORD2T-A0: /init propi en marxa…` a `/dev/kmsg` i a `/dev/pmsg0` (pstore).
3. Crea un gadget USB per configfs: `1d6b:0104`, número de sèrie **`NORD2T-A0`**, una funció ACM (port sèrie).
4. Cada 2 s escriu una línia `NORD2T-A0: viu t=…` al port sèrie.
5. Als **120 s** reinicia el telèfon cap a **fastboot**. No retorna mai (evita el *panic* amb `PANIC_TIMEOUT=1`).

Configuració del kernel `.3102` comprovada amb `IKCONFIG` del mateix `boot.img`: `USB_CONFIGFS_ACM=y`, `USB_MTU3_DUAL_ROLE=y`, `TCPC_MT6360=y`, `PSTORE_PMSG=y`, `PSTORE_CONSOLE=y`, `RD_GZIP=y`, `DEVTMPFS` desactivat, `KEXEC` desactivat.

## Decisió: provar a `boot_b` (la ranura activa)

El pla inicial era escriure a la ranura inactiva. S'ha canviat:

- La ranura A conté el firmware **`.2701`** (anterior). Combinar-la amb un kernel `.3102` afegiria una variable nova.
- El retorn automàtic de B a A no està demostrat en cap Nord 2T.
- `/init` torna sol a fastboot, i des de fastboot restaurar `boot_b` és una sola ordre.

Imatges per restaurar (al PC, `~/nord2t`): `magisk_patched.img` (estat actual) i `extret/boot.img` (fàbrica, verificat amb AVB).

## Procediment

**0. Abans de res (una sola vegada)**: comprovar com s'arriba a fastboot amb botons, per si el telèfon es penja. Apaga el telèfon i prova **Baixar volum + Engegada**. Si no, **Pujar + Baixar volum + Engegada**. Anota quina funciona i després `fastboot reboot`.

**Condicions**: bateria > 50 %, cable que no s'hagi desconnectat, connexió directa sense hub.

```bash
cd ~/nord2t
gunzip -k a0-boot.img.gz && sha256sum -c a0-boot.img.sha256
adb reboot bootloader
fastboot getvar current-slot          # ha de dir b
fastboot flash boot_b a0-boot.img
fastboot reboot
```

En una segona terminal, mentre arrenca:

```bash
watch -n1 'lsusb | grep -E "1d6b:0104|22d9"'
```

## Com interpretar el resultat

| Què veus | Què vol dir |
|---|---|
| `1d6b:0104` a `lsusb` i línies `NORD2T-A0` amb `sudo cat /dev/ttyACM0` | **Èxit complet**: el nostre `/init` s'executa i l'USB funciona. |
| No surt `1d6b:0104`, però al cap d'uns 2 min el mòbil torna **sol** a fastboot | **Èxit parcial**: `/init` s'executa, però el gadget USB no. |
| Torna a Android (logo OnePlus, ADB) | Ambigu: el LK no ha acceptat la imatge, o el kernel ha fet *panic*. Llegir `bootreason` i pstore. |
| Pantalla fixa i res més de 3 min | El sistema s'ha penjat. Forçar l'apagada i entrar a fastboot amb botons. |
| El dispositiu `22d9:0006` (preloader) | Atura't i no facis res més. |

## Tornar enrere (sempre, en acabar)

Des de fastboot:

```bash
fastboot flash boot_b magisk_patched.img
fastboot reboot
```

Després, des d'Android amb root, llegir les proves que hagin quedat:

```bash
adb shell getprop ro.boot.bootreason
adb shell "su -c 'ls /sys/fs/pstore; grep -a NORD2T-A0 /sys/fs/pstore/* | head -20'"
```

## Riscos coneguts

- No s'ha executat `/init` en cap emulador ni en el maquinari; només s'ha compilat (`zig cc`, aarch64 musl estàtic).
- Un *watchdog* de MediaTek podria reiniciar el telèfon si cap procés d'Android l'alimenta. Es veuria com un reinici abans dels 120 s.
- El cable ha fallat diverses vegades durant la sessió. Un tall durant `fastboot flash` deixaria `boot_b` a mitges, però es pot tornar a flashejar des de fastboot.

---

# Prova A0.1 · Shell interactiu per USB

Resultat d'A0 (vegeu `registres/2026-12-14-prova-a0.md`): `/init` s'executa com a PID 1 i el gadget USB s'enumera al PC, però el port sèrie no va mostrar text. A0.1 ho ataca de manera convencional:

- S'afegeix **BusyBox** estàtic (aarch64, musl), compilat des de `mirror/busybox@371fe9f` amb `zig cc` 0.17.1 (`CONFIG_STATIC=y`, sense `SHA*_HWACCEL` ni `TC`). SHA-256 `54efc8187750092e52029bf6213f3e8a114ab1955e6070fe7cbdca1eb1d6993a`.
- `/init` obre `ttyGS0` en **mode bloquejant** en un procés fill amb terminal de control (com un `getty`) i hi executa `sh`. Si el shell surt, el torna a obrir.
- Ordre **`rb`**: reinici cap a fastboot. El reinici automàtic passa a **15 min**. `touch /tmp/stay` el desactiva.
- Les línies d'estat periòdiques a `kmsg`/pstore inclouen l'estat del `tty` i l'`errno`, perquè queden registrades encara que es perdi l'inici.

Imatge: `a01-boot.img`, SHA-256 `74c3ee4674f1499a0d1c493bb2b106e072b428c38950ba11a593070f9e08355f`. Kernel, DTB i capçalera idèntics als de fàbrica (comprovat per `a0/build.py`).

## Procediment A0.1

```bash
cd ~/nord2t
gunzip -k a01-boot.img.gz && sha256sum -c a01-boot.img.sha256
adb reboot bootloader
fastboot getvar current-slot     # b
fastboot flash boot_b a01-boot.img
fastboot reboot
# quan lsusb mostri 1d6b:0104:
sudo apt install picocom   # una sola vegada
sudo picocom /dev/ttyACM0  # prem Enter; per sortir: Ctrl+A i després Ctrl+X
```

Al shell, `uname -a; cat /proc/cpuinfo | head; free; ls /sys/class/udc`. Per acabar: `rb`. Des de fastboot, restaurar `boot_b` amb `magisk_patched.img`.
