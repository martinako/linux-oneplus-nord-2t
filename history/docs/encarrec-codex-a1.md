# Encàrrec per a Codex · A1: kernel 4.19 compilat des de codi

Data: 14 de desembre de 2026. Autor: Claude, per encàrrec del propietari. Respon en català.

## 0. Abans de començar: llegeix el context

Aquest repositori (`martinako/nord2t-linux`) és el registre comú del projecte. Llegeix, en aquest ordre:

1. `README.md`: objectiu, fases i **normes** (sobretot les de privacitat).
2. `docs/auditoria-fase1.md`: fonts, vies A i B, i errors detectats a l'anàlisi prèvia.
3. `docs/dispositiu.md`: la unitat de proves, firmware, adreces i hashes de les imatges de fàbrica.
4. `docs/prova-a0.md` i `registres/2026-12-14*.md`: què s'ha provat i amb quin resultat.
5. `a0/init.c` i `a0/build.py`: l'`/init` i el constructor d'imatges que ja funcionen.

## 1. On som (14-12-2026)

- Unitat: **OnePlus Nord 2T CPH2399**, projecte **21881**, OxygenOS **`CPH2399_14.0.0.3102(EX01)`**, kernel de fàbrica `4.19.191+ #1 SMP PREEMPT Wed Oct 28 10:34:24 CST 2026`.
- Bootloader **desbloquejat**. Ranura activa **B**; la ranura A conserva el `.2701`.
- **Root** amb Magisk 31.1 a `boot_b`.
- **Còpia de seguretat** de 76 particions verificada amb SHA-256, al PC del propietari a `~/nord2t/backups`. **Privada: no la llegeixis, no la copiïs i no la pugis.**
- **A0 / A0.1 funcionen**: el kernel de fàbrica + el nostre `/init` arrenquen des de `boot_b` i donen un shell de BusyBox per USB (`/dev/ttyACM0`).
- Adreces confirmades amb root: pstore `0x48090000`/`0xe0000` i framebuffer `0x76e10000`. Coincideixen amb MT6891-Mainline. Panell segons el LK: `oplus20615_samsung_ams643ye05`.

### Fitxers al PC del propietari (`~/nord2t`)

| Fitxer | Què és |
|---|---|
| `ota-3102.zip` | OTA completa, MD5 `a0bc55bb8b50fd1deb468365a5a7d168` |
| `extret/boot.img` | `boot` de fàbrica `.3102`, SHA-256 `3b55631c…13b2` (verificat amb AVB) |
| `extret/dtbo.img`, `extret/vbmeta.img` | de la mateixa OTA |
| `magisk_patched.img` | imatge per restaurar `boot_b` a l'estat actual |
| `a0-boot.img`, `a01-boot.img` | imatges de prova (hashes a `docs/`) |
| `backups/` | **privat**: no s'hi toca |

## 2. La tasca: A1

**Objectiu**: compilar el kernel 4.19 d'OnePlus des de codi de manera que es comporti com el de fàbrica `.3102`, i empaquetar-lo amb el ramdisk d'A0.1, **sense flashejar res**.

1. **Codi**: `OnePlusOSS/android_kernel_oneplus_mt6893`, branca `oneplus/mt6893_14_14.0.0_nord_2t_5g` (commit consultat `a5cdca1a88dc328a44dee724193830254fc551da`). Mira si hi ha una branca o un commit més nou que correspongui al `.3102` (kernel de l'octubre de 2026).
2. **Configuració**: fes servir `a1/config-3102`, extreta amb `IKCONFIG` del `boot.img` de fàbrica. **No** la `k6893v1_64_defconfig` d'Android 12, que era un error de l'anàlisi prèvia. Compara-la amb `k6893v1_64_k419_ab_defconfig` i documenta les diferències.
3. **Compilador**: el kernel de fàbrica es va compilar amb `Android clang 11.0.1 (r383902)` (`CONFIG_CLANG_VERSION=110001`). Fes-lo servir o justifica'n un altre.
4. **Canvis mínims (criteri Ponytail)**: només `CONFIG_LOCALVERSION="-nord2t-a1"`, perquè `uname -r` demostri que el kernel és nostre. Res més a la primera compilació.
5. **Empaquetat**: `a0/build.py` substitueix el ramdisk però copia el kernel de fàbrica. Afegeix-hi una opció `--kernel` per fer servir el nostre `Image.gz`. **Manté el DTB de fàbrica** (`unpacked/dtb`) en aquesta primera prova.
6. **Verificació sense telèfon**:
   - `extract-ikconfig` del kernel nou vs `a1/config-3102`: diferències llistades;
   - mida i cadena de versió;
   - el `boot.img` resultant passa `unpack_bootimg` amb la mateixa capçalera que la de fàbrica.

### Lliurables

- Script reproduïble `a1/build-kernel.sh`, que descarregui el toolchain i el codi i compili.
- `docs/prova-a1.md` amb el procediment de prova i de tornada enrere, en el format de `docs/prova-a0.md`.
- Imatge `a1-boot.img` amb el seu SHA-256. La imatge **no** es puja al repositori: deixa-la a `~/nord2t/`.
- Un registre a `registres/` amb el que hagis fet i el que hagi fallat.

### Criteris d'èxit (a la prova, que farà el propietari)

Al shell d'A0.1: `uname -r` → `4.19.191-nord2t-a1`, i el gadget USB i el shell funcionen igual que amb el kernel de fàbrica.

## 3. Normes

- **No flashegis, no reiniciïs i no modifiquis el telèfon.** Les proves les fa el propietari, seguint `docs/prova-*.md`.
- **Privacitat**: mai al repositori el número de sèrie, l'IMEI, les MAC, `ogauge_auth`, `backups/` ni imatges de particions. El `.gitignore` ja bloqueja `*.img`.
- Cada afirmació, amb el seu origen: **[M]** el teu telèfon, **[N]** un altre Nord 2T, **[P]** una altra placa, **[C]** codi oficial o **[H]** hipòtesi.
- Mentrestant, Claude treballa en la **via B** (DTS del `karen` per a MT6891-Mainline). No toquis `b/` ni `docs/via-b*.md` sense coordinar-ho.

## 4. Revisió

Si tens Ponytail instal·lat, fes servir `/ponytail full` per a la compilació i `/ponytail-review` abans de lliurar. Si no, aplica'n el criteri: el canvi més petit que es pugui verificar, i explicita què queda sense provar.
