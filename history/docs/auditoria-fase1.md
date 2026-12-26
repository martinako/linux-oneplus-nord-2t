# Nord 2T (`karen`) · Auditoria de viabilitat, fase 1

Claude · 14 de desembre de 2026 · Revisió independent de l'encàrrec `Nord2T_per_a_Claude_Code.md`

> **Document històric (14-12-2026).** Es va escriure abans de tocar el telèfon, quan la referència era el `.3001`. La unitat ara té el `.3102`, i les proves A0 i A0.1 n'han superat diverses incògnites. L'estat vigent és a `README.md`, `docs/dispositiu.md` i `registres/`.

Abast: recerca de codi i documentació pública. No s'ha tocat cap telèfon. `Nord2T.sh` no estava disponible en aquesta sessió.

## 1. Veredicte curt

Avui és viable, però **no hi ha cap prova pública que un kernel Linux no-Android hagi arrencat en un `karen`**. Les dues proves sòlides que existeixen són de plaques germanes (realme GT Neo, projectes 20615 i 21651) amb un altre LK.

Per a la **primera consola** recomano la **via A esglaonada**: primer el kernel de fàbrica `.3001` sense canvis i amb un `initramfs` propi, i després el mateix kernel 4.19 compilat des de codi. Així se separa "LK accepta la imatge" de "el nostre kernel funciona". Per al **llarg termini** recomano la **via B** (MT6891-Mainline 7.3.x): és l'única que permet canviar de distribució amb un kernel modern. Abans, però, cal resoldre tres bloquejos que avui la farien fallar en silenci al `karen` (secció 4).

La primera prova real requereix **bootloader desbloquejat** (amb esborrat de dades) i **escriure a `boot_b`**, perquè en aquest model `fastboot boot` no executa la imatge. Totes dues coses queden fora de la fase 1 i les has de decidir tu.

## 2. Errors o punts febles de l'anàlisi prèvia (Codex)

| # | Afirmació a l'encàrrec | Què he trobat | Font |
|---|---|---|---|
| E1 | La configuració de referència és `k6893v1_64_defconfig` de la branca `mt6893_s_12.1_oneplus_nord2t`. | És una branca d'Android 12 i una configuració no A/B. El kernel `.3001` (4.19.191) correspon a la branca `oneplus/mt6893_14_14.0.0_nord_2t_5g` i la configuració és `k6893v1_64_k419_ab_defconfig`. La placa és `oplus6893_21881.dts`. | `OnePlusOSS/android_kernel_oneplus_mt6893@a5cdca1a88dc328a44dee724193830254fc551da`; `esp0xdeadbeef/oneplus-nord2t-karen@3ce8f43`, `docs/nixos-blockers.md` |
| E2 | La 21651 fa servir BQ28Z610 i el Nord, BQ27541, així que el mesurador difereix. | Probablement no difereix. La DTS oficial de `karen` declara el node `oplus,bq27541-battery@55` al bus `i2c7` amb la propietat `qcom,batt_bq28z610`: és el controlador OPlus "bq27541" treballant en mode BQ28Z610, a la mateixa adreça 0x55 que la 21651. El que canvia és el bus i els pins. Cal confirmar-ho a la unitat. | `a5cdca1`, `arch/arm64/boot/dts/mediatek/cust_mt6893_oplus_charge_21881.dtsi` (cap a la línia 405); `MT6891-Mainline/linux@d3657cd`, `mt6893-op6893-21651-boot.dts` |
| E3 | Identificar "la revisió de cada prova" a MT6891-Mainline. | Les proves es poden rastrejar: `21651-STATUS.md` associa la imatge `fd5d000e481b` al commit `eaffb21fe`, que és el pare de `d3657cd`. El que falta és l'**empaquetador** (`mt6893-direct/pack.py`, `21651/build.sh`), que no és públic. Les fonts estan fixades, però la imatge no es pot regenerar exactament. *(Corregit després de la revisió independent.)* | `hzyry2046/docs-op6893@f93192d`, `op6893/linux/21651-STATUS.md:9-15`, `CONNECTIVITY-STATUS.md:139` |
| E4 | "Inventari comunitari d'un CPH2401" com a font fiable de components. | És útil, però conté un error: la capçalera diu "RMX3031/CPH2401". RMX3031 és el realme GT Neo (20615), no el Nord 2T. Els components es poden aprofitar, però cal confirmar-los amb la DTS oficial (ja ho he fet per al FT3518 i el mesurador). | `praveenxsharma/android_device_oplus_karen@565e917`, `KAREN_LOS20_DEVICETREE_PROGRESS.md`, línia 3 |
| E5 | La 21651 és una placa diferent amb el seu propi carregador. | La 21651 funciona **amb el LK i el DTBO de la 20615**, segons el comentari de la seva DTS. Les dues proves fan servir doncs el mateix LK de realme. El `karen` té un LK d'OnePlus d'Android 14, que es comporta diferent (rebutja `fastboot boot` amb `lk_crash`). | `d3657cd`, `mt6893-op6893-21651-boot.dts`, comentari final |
| E6 | Falta una font clau. | `esp0xdeadbeef/oneplus-nord2t-karen` va molt més enllà del README citat: inventari d'un CPH2399 `.3001`, una prova a `boot_b` que va funcionar, la constatació que el kernel de fàbrica no té `CONFIG_KEXEC`, un kernel 4.19 compilat però **mai arrencat**, i una escala de recuperació amb mtkclient. | `3ce8f43`, `docs/device.md`, `docs/hardbrick-recovery.md`, `docs/follow-up.md`, `docs/nixos-blockers.md` |

## 3. Evidències i incògnites, separades per origen

Llegenda: **[M]** el teu telèfon · **[N]** un altre Nord 2T · **[P]** una altra placa MT6893 · **[C]** codi i configuració oficials · **[H]** hipòtesi

| Tema | Què se sap | Origen | Què falta |
|---|---|---|---|
| Registres d'arrencada de la teva unitat | Cap. | [M] | Tot l'inventari de la secció 5. |
| Identitat del maquinari | CPH2399/CPH2401, `OP557AL1`, projecte 21881. Hi ha configuracions per a 21881 i 21882 a `odm`. | [N] [C] | Quin projecte té la teva unitat (21881 o 21882). |
| Esquema de particions | A/B virtual, particions dinàmiques, AVB 1.2, `boot_a`/`boot_b`, imatge de capçalera v2, sense `cache` ni `recovery`. | [N] | La teva disposició GPT. |
| `fastboot boot` | Les imatges es transfereixen senceres però tornen al sistema amb `lk_crash` sense haver-se executat. Passa tant amb la imatge de fàbrica com amb una de modificada. | [N] `esp…/docs/recovery.md`, `lineage-port.md:276-292` | Repetir-ho no aportaria res. Ho tractem com a no apte. |
| Prova a la ranura inactiva | Una imatge Lineage Recovery (kernel i DTB de fàbrica amb un ramdisk diferent) escrita a `boot_b` **va arrencar**. Es van desar els bytes originals i es van restaurar exactes. | [N] `README.md:546-562` | Si val per al teu LK i el teu firmware. |
| kexec des del kernel de fàbrica | No és possible: `CONFIG_KEXEC` desactivat. | [N] [C] | Res. Aquesta via queda descartada sense kernel propi. |
| Kernel 4.19 compilat des de codi | Compila i el `boot.img` passa l'auditoria, però **no s'ha arrencat mai** en un `karen`. Amb la configuració exacta de fàbrica queden 127 diferències de CRC amb els mòduls (Wi-Fi i Bluetooth sobretot). La xifra de 249 era d'una compilació anterior (`nixos-blockers.md:319-325`). | [N] `follow-up.md` | Primera arrencada real. Els mòduls no afecten si tot el que cal per a la consola va integrat al kernel. |
| USB gadget amb el 4.19 | `USB_MTU3=y`, `USB_CONFIGFS_ACM=y`, `RNDIS=y`, `SCSI_UFSHCD=y`, `PSTORE_RAM=y`, `MODULE_SIG_FORCE=y`. | [C] `k6893v1_64_k419_ab_defconfig@a5cdca1` | La `defconfig` publicada és més antiga que la configuració integrada al `.3001`. Cal confirmar-ho amb `extract-ikconfig` sobre el `boot.img` de l'OTA (sense telèfon) o amb `/proc/config.gz`. |
| Linux modern en MT6893 | 20615: Debian des de `cache`. 21651: Debian i systemd 257 des de `userdata`, consola ACM i ECM/SSH per USB, UFS, FT3518, BQ28Z610, MP2650. | [P] `docs-op6893@f93192d` | Res d'això està provat al `karen`. |
| Tàctil | FT3518 a 0x38 amb interrupció al GPIO 21, igual que la 21651. Al `karen` va pel bus `i2c0`, amb reset al GPIO 20. | [C] `oplus6893_21881.dts:857-875`; [P] DTS 21651 | Comprovar que `i2c0` correspon a `i2c@11015000`. Queda per a una fase posterior. |
| Monitor extern | USB-C 2.0. No s'ha trobat DP Alt Mode a la DTS (sense `fsa4480` com a mux de DP). | [C] [H] | Repetir la prova HDMI amb l'adaptador identificat. Si va funcionar, el més probable és que fos DisplayLink o similar, que a Linux necessita `evdi` i el gestor propietari. |
| Recuperació profunda | El preloader (`22d9:0006`) respon a mtkclient en mode de només lectura. Hi ha DAA activat. **La recuperació des de BROM no està demostrada.** | [N] `hardbrick-recovery.md` | És un risc per a qualsevol prova que escrigui particions. |

## 4. Comparació de les dues vies (criteri Ponytail: el canvi més petit verificable)

### Via A · Kernel del fabricant 4.19 i espai d'usuari mínim

- **Què es reutilitza**: LK, preloader, DTB i DTBO de fàbrica byte per byte, el format `boot.img` que el LK ja accepta, els controladors UFS, USB i pantalla del fabricant.
- **Canvi imprescindible**:
  - **A0**: el kernel `.3001` sense tocar i un ramdisk nou amb un `/init` estàtic (BusyBox) que configuri un gadget ACM per configfs.
  - **A1**: el mateix, amb el kernel compilat des de `a5cdca1` (`k419_ab_defconfig` + `IKCONFIG` + una cadena de versió pròpia).
- **Prova d'èxit**: el PC veu un dispositiu USB nou amb un VID:PID i un número de sèrie propis (no els d'ADB). La consola respon amb la marca del nostre `/init` i `uname -a`. A A1 la versió és la nostra.
- **Pros**: el menor nombre de variables noves, i l'esquema de capçalera i DTB ja està provat al `karen` [N].
- **Contres**: el 4.19 és antic. Les versions recents de systemd pugen el kernel mínim, cosa que limitarà distribucions modernes completes. A més, és codi del fabricant que no es podrà mantenir a llarg termini.

### Via B · MT6891-Mainline 7.3.3 adaptat al `karen`

- **Què es reutilitza**: el SoC (rellotges, pinctrl, UFS, MTU3, simpledrm, Panfrost), el controlador `edt-ft5x06` amb el FT3518, `bq27xxx` amb el BQ28Z610, `mp2650-otg`, la fusió d'FDT del LK i la interfície per triar el sistema de fitxers arrel.
- **Bloquejos objectius al `karen`** (`d3657cd`):
  1. ~~Resolt el 14-12-2026 per a la unitat de proves (vegeu `docs/dispositiu.md`)~~ `op6893-boot.c` atura el sistema amb un *panic* si el FDT del LK **no té** una reserva pstore exactament a `0x48090000`/`0xe0000`, i la consola primerenca escriu a l'adreça fixa `0x4811f000`. Cap d'aquests valors està verificat al `karen`. Si no coincideixen, el sistema s'atura abans de mostrar res.
  2. No hi ha DTS per al `karen`. La 21651 té adreces de *framebuffer*, buses I²C i GPIO propis.
  3. L'empaquetador `mt6893-direct` no és públic. Caldria escriure'n un per a capçalera v2 amb A/B, o demanar-lo.
  4. No hi ha cap prova amb el LK d'OnePlus d'Android 14.
- **Canvi imprescindible per a la primera consola**: una DTS `mt6893-op6893-21881-boot.dts` mínima (UFS, USB/MTU3 i el gadget, sense pantalla ni tàctil), una configuració `CONFIG_ARM64_OP6893_21881` i, si cal, fer que la comprovació de pstore accepti els valors del `karen` llegits del seu FDT real.
- **Prova d'èxit**: la mateixa que a la via A, a més de la marca `OP6893-DIRECT` al registre de pstore llegit en l'arrencada següent.

### Tria

| Objectiu | Via | Per què |
|---|---|---|
| Primera consola | **A0, després A1** | A0 només aïlla una variable: si LK accepta un ramdisk propi i el gadget USB funciona. A1 prova el kernel propi. Si A0 falla pel LK, l'AVB o la ranura, B també quedaria bloquejada. Si falla pel ramdisk o pel `/init`, en canvi, no diu res de B. |
| Llarg termini | **B** | Kernel modern, distribució intercanviable, i ja hi ha systemd i Debian funcionant en plaques germanes. |

**Què em faria canviar d'opinió**:
- Si el FDT real del `karen` (vegeu la secció 5) té la reserva pstore a `0x48090000`/`0xe0000` i algú publica l'empaquetador, saltaria directament a B després d'A0.
- Si A0 no arrenca (per AVB, per la capçalera o pel LK), cap de les dues vies avança fins entendre el LK.
- Si una prova A1 mostra que el kernel compilat es comporta diferent del de fàbrica (mòduls o signatures), passaria a B abans.

## 5. Auditoria ADB de només lectura

Totes aquestes consultes funcionen **sense root** i no escriuen res. Les que Android pot bloquejar per SELinux estan marcades amb (?). No s'hi inclouen números de sèrie, IMEI ni adreces MAC. Abans, selecciona el dispositiu amb `adb devices -l` i `export ANDROID_SERIAL=…`, així no s'actua sobre cap altre equip connectat.

```bash
adb shell getprop ro.product.model            # CPH2399 / CPH2401
adb shell getprop ro.product.device           # OP557AL1
adb shell getprop ro.build.display.id         # compilació OxygenOS
adb shell getprop ro.build.version.security_patch
adb shell getprop ro.boot.prjname             # (?) 21881 / 21882
adb shell getprop ro.boot.slot_suffix         # ranura activa
adb shell getprop ro.boot.flash.locked        # estat del bootloader
adb shell getprop ro.boot.verifiedbootstate   # green/orange
adb shell getprop sys.oem_unlock_allowed      # interruptor "Desbloqueig OEM"
adb shell getprop ro.boot.dynamic_partitions
adb shell getprop ro.virtual_ab.enabled
adb shell uname -a                            # versió exacta del kernel
adb shell cat /proc/cmdline                   # (?) arguments del kernel
adb shell 'zcat /proc/config.gz | grep -E "KEXEC|USB_CONFIGFS_ACM|PSTORE|IKCONFIG|MODULE_SIG"'   # (?)
adb shell ls -l /dev/block/by-name/            # (?) noms de les particions
adb shell cat /proc/device-tree/model          # (?)
adb shell cat /proc/device-tree/compatible     # (?)
adb shell ls /proc/device-tree/reserved-memory # (?) clau per a la via B
adb shell cat /sys/class/typec/port0/*         # (?) rols USB-C
```

Per la via B fa falta comprovar si existeix el node pstore i quins valors `reg` té:

```bash
adb shell 'for d in /proc/device-tree/reserved-memory/*; do echo "$d"; xxd -p "$d/reg" 2>/dev/null; done'   # (?)
```

Si SELinux ho bloqueja, l'alternativa sense tocar el mòbil és el DTB estàtic de l'OTA `.3001` aplicant-hi l'*overlay* 21881. Ara bé, el LK hi pot afegir reserves en temps d'arrencada, així que **el valor definitiu només surt de `/sys/firmware/fdt`, que requereix root**.

## 6. Disseny de la primera prova (A0), sense executar-la

**Precondicions** (cap es compleix ara):
- Bootloader desbloquejat, cosa que esborra les dades.
- Còpia de seguretat verificada de `boot_a`, `boot_b`, `vbmeta*` i `dtbo`, amb el hash SHA-256 de cadascuna.
- Hash de **totes** les particions `_b` (no només `boot_b`), comparat amb `.3001`. A l'altre Nord 2T, la ranura B conservava firmware de 2024 (`lineage-port.md:791`). Activar B pot fer servir `dtbo_b`/`vbmeta_b` antics, i això porta risc de desajust o d'*anti-rollback*.
- **El retorn automàtic a A no està demostrat** en cap Nord 2T (`new-device-readiness.md:402-409`). Abans d'A0 cal acceptar que la recuperació és manual (Power + Vol+ i després `fastboot --set-active=a`) o fer primer una prova específica de retorn automàtic. També cal comprovar si es pot arribar a fastboot amb una combinació de tecles des d'un estat penjat.
- OTA completa `.3001` de la mateixa variant, descarregada i verificada.
- El PC amb `fastboot` i `adb` provats amb el telèfon **connectat directament** (a través d'un *dock* la ranura de fastboot no apareix [N]).

**Imatge**:
- El kernel i el DTB de `boot_a` byte per byte.
- Un ramdisk nou amb `/init` = BusyBox estàtic que munta `proc`/`sys`/`configfs`, crea un gadget ACM amb un **VID:PID i un número de sèrie inventats i propis** (per exemple, sèrie `NORD2T-INIT-001`) i deixa un `getty` a `ttyGS0`.
- La capçalera la genera `unpack_bootimg`/`mkbootimg` amb els mateixos paràmetres que la de fàbrica: adreça del DTB `0x47c80000`, nivell de pedaç, i la mateixa compressió del ramdisk (la `defconfig` no admet LZ4, XZ ni LZO).
- La imatge porta una capçalera AVB `NONE` de 64 MiB, com la imatge que ja va arrencar a l'altre Nord 2T (`lineage-port.md:321-322`). Una imatge sense aquesta capçalera no s'ha provat mai.
- `/init` escriu una marca a `/dev/pmsg0` i, després d'un temps fix, fa `reboot bootloader`. Si el telèfon acaba a fastboot sense que l'hi haguem demanat, això ja prova que el nostre `/init` s'ha executat, encara que l'ACM falli.

**Com saber què ha passat**:

| Observació al PC | Interpretació |
|---|---|
| `fastboot flash` diu OK | Només s'ha transferit. No prova res més. |
| Apareix un USB amb el VID:PID i la sèrie propis, i la consola mostra la nostra marca | **Èxit: s'ha executat el nostre `/init`.** |
| Torna a aparèixer fastboot sol, després del temps fixat | El nostre `/init` s'ha executat (el `reboot bootloader`). |
| Apareix un ADB o un MTP d'OnePlus | Retorn a Android. **Ambigu**: amb `CONFIG_PANIC_TIMEOUT=1` un *panic* del kernel (per exemple, un ramdisk illegible) també reinicia en 1 s. Mira `ro.boot.bootreason` (`kernel_panic` o `lk_crash`) i `/sys/fs/pstore` (requereix root). |
| Apareix `22d9:0006` o el logo en bucle | Error de LK o del preloader. Atura't. |
| Res durant més de 60 s | El kernel s'ha penjat. Força el reinici (Power + Vol+ uns 10 s) i comprova si Android torna a la ranura A. |

**Recuperació**:
- L'escriptura es fa **només a `boot_b`**, i la ranura activa continua sent `a`.
- Per provar: `fastboot --set-active=b` i reinici. Si falla, el LK hauria de tornar a la ranura A després de diversos intents (cal confirmar-ho al teu LK).
- Restaurar `boot_b` amb els bytes desats i tornar a activar `a`.

**Atura't si**:
- No tens les còpies amb hash.
- `fastboot getvar current-slot` no respon amb el cable directe.
- El telèfon entra a `22d9:0006` sense que ho hagis demanat.
- Apareix qualsevol avís d'*anti-rollback*.
- La bateria està per sota del 50 %.

**Si la consola USB falla, altres evidències**:
- Amb A0 la pantalla manté la imatge del LK, i això no prova res.
- El `reboot bootloader` i la marca a `pmsg` de més amunt.
- La vibració via `sysfs` (`MTK_VIBRATOR=y`). El Nord 2T no té LED de notificacions.
- Amb la via B, el registre de pstore es llegeix en l'arrencada següent (requereix root a Android o una segona arrencada de Linux).

## 7. Taula per a Codex

| ID | Objecció o dubte | Font o prova necessària | Impacte en el pla | Què ha de comprovar Codex |
|---|---|---|---|---|
| C1 | La configuració citada és la d'Android 12, no la de `.3001`. | `a5cdca1`, `k6893v1_64_k419_ab_defconfig` | Mitjà: canvia el codi de partida d'A1. | Fer el *diff* de la configuració de fàbrica extreta del `boot.img` `.3001` (`extract-ikconfig`) contra la `k419_ab_defconfig`. |
| C2 | La comprovació de pstore a `op6893-boot.c` pot aturar el `karen`. | El FDT real del `karen`, o la DTS de l'OTA amb l'*overlay* 21881 | Alt per a la via B. | Extreure el DTB i el DTBO `.3001`, aplicar l'*overlay* 7 (`oplus6893_21881`) i buscar `reserved-memory` amb pstore o ramoops. |
| C3 | El mesurador potser és BQ28Z610 i no BQ27541. | `cust_mt6893_oplus_charge_21881.dtsi:405-412` | Baix ara, mitjà per a l'energia. | Confirmar el bus `i2c7`, l'adreça i els pins al DTB resolt. |
| C4 | L'empaquetador `mt6893-direct` no és públic. | — | Alt per a la reproducibilitat de B. | Escriure un empaquetador de capçalera v2 basat en `mkbootimg` que copiï els camps de la capçalera de fàbrica, i comparar-ne el resultat camp per camp. |
| C5 | Si A0 valida LK + ramdisk propi + ACM. | La prova A0 (quan tu ho autoritzis) | Bloqueja A1 i B. | Generar el ramdisk A0 i un script de verificació al PC (VID:PID, sèrie, marca) **sense flashejar res**. |
| C6 | Recuperació des de BROM no demostrada. | `esp…/docs/hardbrick-recovery.md` | Alt si una escriptura surt malament. | Documentar què es pot fer si `boot_a` també fallés; no fer cap prova amb DA. |
| C7 | La prova de pantalla HDMI de què et recordes. | L'adaptador real | Baix per a la fase 1. | Identificar el model i el xip de l'adaptador. |

**Desacords oberts**: si val la pena A1 o es va directament de A0 a B. Si es pot llegir `reserved-memory` sense root en aquesta compilació.

**Tasca concreta per a Codex (sense duplicar feina)**: implementar **C2 + C1** a partir de l'OTA pública `.3001` (cap accés al telèfon). Lliurables: el DTB resolt de `karen` amb l'*overlay* 21881 aplicat, un informe amb `reserved-memory` (pstore/ramoops, *framebuffer*), `i2c0`/`i2c7`, nodes USB i la configuració efectiva del kernel `.3001` comparada amb `k419_ab_defconfig`. Res de flash ni de root.

| C8 | El retorn automàtic de B a A no està demostrat. | `new-device-readiness.md:402-409` | Alt: condiciona tota la recuperació. | Dissenyar (no executar) una prova de retorn automàtic amb una imatge B que falli segur, i saber quants intents fa el LK abans de tornar. |
| C9 | Les particions `_b` poden ser d'una altra generació de firmware. | `lineage-port.md:791` | Alt. | Preparar un script de només lectura que calculi el hash de cada `_b` i el compari amb `.3001`. |

## 8. Revisió independent (EGM)

S'ha fet un primer pas *goldfish*: un revisor amb context nou i només amb aquesta proposta i les fonts clonades. Ha confirmat E1, E2, E4, E5, E6, la comprovació de pstore i els fets de `lk_crash` i `boot_b`. També ha trobat:

- **Un error meu (E3)**, ja corregit.
- **Una xifra desfasada** (de 249 a 127 diferències de CRC).
- **Tres forats a A0**: el *panic* del kernel es confon amb un retorn a Android, el retorn automàtic a A no està demostrat, i hi ha risc amb la resta de particions `_b`. Tots tres estan integrats a la secció 6 i com a C8 i C9.
- La revisió confirma que els mòduls i `MODULE_SIG_FORCE` no afecten A0: els controladors MTU3, TCPC i l'ACM de configfs van integrats al kernel.

Queda pendent una segona revisió amb el connector EGM real (no instal·lat en aquesta sessió). Ponytail tampoc estava disponible: he aplicat els criteris de l'encàrrec manualment.
