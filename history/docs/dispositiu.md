# Unitat de proves

Lectura per ADB sense root, 14 de desembre de 2026. No s'hi inclouen identificadors únics.

| Camp | Valor |
|---|---|
| Model | `CPH2399` (variant europea) |
| Dispositiu | `OP557AL1` |
| Projecte OPlus | `21881` |
| Firmware | `CPH2399_14.0.0.3102(EX01)` (actualitzat el 14-12-2026; abans `.2701`) |
| Android | 14, pedaç de seguretat 2026-01-01 |
| Kernel | `4.19.191+ #1 SMP PREEMPT Wed Oct 28 10:34:24 CST 2026` (`.3102`; amb el `.2701` era del `Fri Jan 9 15:11:15 CST 2026`) |
| Ranura activa | `_b` des de l'actualització a `.3102` (la ranura A conserva el `.2701`) |
| Particions | dinàmiques, A/B virtual |
| Bootloader | **desbloquejat** el 14-12-2026 (`flash.locked=0`), arrencada verificada `orange` |
| Desbloqueig OEM | permès (`sys.oem_unlock_allowed=1`) |
| Root | Magisk 31.1 a `boot_b` (14-12-2026) |
| `/proc/device-tree/model` | Permís denegat (SELinux) |

## Memòria reservada (només els noms)

`/proc/device-tree/reserved-memory` és llegible sense root. Hi apareixen, entre d'altres:

- `mblock-16-pstore`: la reserva que comprova `op6893-boot.c` a la via B. Sense root el `reg` no es pot llegir; els nodes `mblock-*` els crea el LK en arrencar.
- `mblock-18-framebuffer`: el framebuffer que deixa el LK.
- `mblock-6-log_store`, `mblock-15-aee_debug_kinfo`, `mblock-17-minirdump`: registres de fallades de MediaTek.

## Diferències amb el Nord 2T de referència

L'altre Nord 2T documentat públicament (`esp0xdeadbeef/oneplus-nord2t-karen`) tenia el firmware `.3001`. Aquesta unitat tenia el `.2701` i ara té el `.3102`, que és posterior. Ni l'un ni l'altre coincideixen exactament amb el `.3001`. Les conclusions d'aquell repositori que depenen del firmware s'han de tornar a comprovar.

## Imatges de fàbrica `.3102` (verificades)

Les imatges surten de l'OTA completa `CPH2399_14.0.0.3102(EX01)`, descarregada amb OS Updater. L'MD5 del zip és `a0bc55bb8b50fd1deb468365a5a7d168`, el mateix que dona l'app i el mateix del fitxer al mòbil. S'han extret amb `payload-dumper-go` 2.1.0.

| Imatge | Mida | SHA-256 |
|---|---|---|
| `boot.img` | 67 108 864 | `3b55631c3e89eaae05422a4077933717fbb6b9883626133f893956ff3c0913b2` |
| `dtbo.img` | 716 800 | `d7146d46f932876d8920fe6a3be3d1b8391ce4f3200ea15843874b547f63e60e` |
| `vbmeta.img` | 4 096 | `47ca928d0a29f77858310dc68ce4b5dcc14b50008ceefed0e0c97a80675488ef` |

Nota: una primera còpia del zip per ADB va arribar malmesa (`bad CRC`, MD5 diferent) per culpa del cable o el port. Cal verificar sempre l'MD5 després de cada `adb pull` gran.

## Adreces de memòria reservada (llegides amb root, `.3102`, ranura B)

Lectura de `/proc/device-tree/reserved-memory/*/reg` amb `su` (14-12-2026):

| Node | Adreça | Mida | Comparació amb MT6891-Mainline (`d3657cd`) |
|---|---|---|---|
| `mblock-16-pstore` | `0x48090000` | `0x000e0000` | **Coincideix exactament** amb el que exigeix `op6893-boot.c`. El *panic* de la via B no es produiria en aquesta unitat. |
| `mblock-18-framebuffer` | `0x76e10000` | `0x01df0000` | **Mateixa adreça base** que el `simple-framebuffer` de la DTS 21651 (`0x76e10000`, mida `0x9f6000`). La reserva del `karen` és més gran (diversos buffers). |

Conseqüència: el bloqueig 1 de la via B (secció 4 de l'auditoria) queda resolt per a aquesta unitat i aquest LK. Falta confirmar que les adreces no canvien entre arrencades.
