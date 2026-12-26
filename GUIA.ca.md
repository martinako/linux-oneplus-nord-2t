# Guia d'instal·lació

[English](GUIDE.md) · **Català**

Com posar Fedora en un OnePlus Nord 2T, pas a pas, i com tornar a Android.

> [!CAUTION]
> - **S'esborra tot el que hi ha al telèfon.** Android no arrenca mentre hi ha Linux.
> - **Es perd la garantia i el mòbil pot quedar inservible.** Ho fas sota la teva responsabilitat.
> - Només s'ha provat en **un** telèfon: `CPH2399` amb el microprogramari `14.0.0.3102(EX01)`. Amb un altre model o una altra versió, **no ho facis**.
> - No hi ha trucades, dades mòbils ni càmeres. No el facis servir com a telèfon principal.

## Què s'ha provat

| Part | Provat |
|---|---|
| Kernel, controladors i serveis | Sí, cada dia al telèfon original. Aquí tenen noms de fitxer nous i els comentaris traduïts |
| Passos 1 i 2: extreure i compilar | Sí, des de zero. Una imatge feta amb l'estructura anterior d'aquests scripts funciona al telèfon original; la d'aquesta versió exacta s'ha compilat però no s'ha arrencat |
| Pas 3: sistema base | Amb una versió anterior de l'script |
| Pas 4: escriure-ho al telèfon | Les mateixes ordres a mà, no l'script sencer |
| Passos 5 i 6: Fedora i Mesa | Amb una versió anterior dels scripts, al telèfon original. Aquesta versió del pas 5 només s'ha provat en un ordinador que emulava ARM, sense la part que crea l'usuari |
| Tota la guia, de l'inici al final, en un telèfon acabat d'esborrar | **No. Si ho fas, [explica com ha anat](CONTRIBUTING.md)** |

## Què necessites

- Un ordinador amb Ubuntu o Debian (x86_64), uns 40 GB lliures i NetworkManager
- Un cable USB bo, connectat directament a l'ordinador, sense cap adaptador múltiple
- Bateria per sobre del 50 %
- L'OTA completa oficial `CPH2399_14.0.0.3102(EX01)`, en un `.zip`. MD5: `a0bc55bb8b50fd1deb468365a5a7d168`

```sh
sudo apt install git clang lld llvm make flex bison bc libssl-dev libelf-dev python3 curl xz-utils \
    gcc-aarch64-linux-gnu libc6-dev-arm64-cross erofs-utils adb fastboot
```

També cal [`payload-dumper-go`](https://github.com/ssut/payload-dumper-go/releases) en una carpeta del `PATH` (provat amb la 2.1.0).

```sh
git clone https://github.com/martinako/linux-oneplus-nord-2t.git
cd linux-oneplus-nord-2t
```

Tot es fa a `~/nord2t-work`. Per fer-ho en un altre lloc: `export WORK=/un/altre/lloc`.

Tria el nom d'usuari que tindràs al mòbil, en minúscules. Els scripts el llegeixen d'aquí; fes servir el mateix terminal per a tots els passos:

```sh
export PHONE_USER=elteunom
```

Es recomana tenir una clau SSH (`ssh-keygen -t ed25519` si no en tens cap): el pas 3 copia la pública.

## Abans de començar: còpia i desbloqueig

1. Actualitza el telèfon fins a la versió `.3102`: *Configuració → Quant al dispositiu*.
2. Copia fora del telèfon tot el que vulguis conservar.
3. A *Opcions per a desenvolupadors*, activa **Desbloqueig OEM** i **Depuració USB**.
4. Desbloqueja el carregador. **Aquest pas ja esborra el telèfon:**

   ```sh
   adb reboot bootloader
   fastboot flashing unlock
   ```

   Confirma-ho a la pantalla del mòbil amb els botons de volum i d'engegada. A partir d'ara, en engegar sortirà un avís «Orange State». És normal.
5. Torna a configurar Android, sense posar-hi res important, i torna a activar la **Depuració USB**.

Molt recomanable si saps fer-ho: amb accés root, copia les particions `nvram`, `nvdata`, `nvcfg`, `persist`, `protect1`, `protect2` i `proinfo`. Contenen l'IMEI i el calibratge **únics** del teu telèfon, i ningú te les pot tornar. Aquesta guia no hi escriu mai, però són l'única cosa que no es pot recuperar de l'OTA. No les comparteixis.

## Instal·lació

### 1. Treu els fitxers del fabricant

```sh
bash install/1-extract.sh ~/Baixades/ota.zip
```

Treu de l'OTA el `boot.img` original i els fitxers del Wi-Fi, el Bluetooth i els altaveus. [Quins són i per què](docs/firmware.md) (en anglès).

### 2. Compila el kernel

```sh
bash install/2-build.sh
```

Triga des d'uns quants minuts fins a més d'una hora, segons l'ordinador. Deixa `nord2t-boot.img`.

### 3. Crea el sistema base

```sh
bash install/3-debian.sh
```

És un Debian petit, sense escriptori. Des d'ell s'instal·la Fedora, i es queda com a **sistema de rescat**. Demana `sudo` i la contrasenya que faràs servir al mòbil.

### 4. Escriu-ho al mòbil

**A partir d'aquí s'esborra el telèfon.** Amb Android engegat i connectat per USB:

```sh
bash install/4-flash.sh
```

Comprova el model, la versió i la bateria, i demana que escriguis `ERASE`. Només escriu a dues particions: `userdata` i el `boot` de la ranura activa. Quan acaba, el mòbil respon a `10.15.19.1` pel cable. A la pantalla només hi ha text.

### 5. Instal·la Fedora

```sh
SYS_LANG=ca_ES.UTF-8 SYS_KEYBOARD=es+cat bash install/5-fedora.sh
```

Baixa la imatge oficial de Fedora 45, la comprova i instal·la GNOME al mòbil amb Internet de l'ordinador. Sense les dues variables queda en anglès i amb teclat americà. L'hora és la de l'ordinador; per canviar-la, `SYS_TZ=Europe/Madrid`.

### 6. Compila la biblioteca gràfica

```sh
bash install/6-gpu.sh
```

La Mesa encara no coneix aquesta GPU, i el mòbil se'n compila una. Triga força: deixa'l endollat. Després, reinicia'l:

```sh
ssh -t $PHONE_USER@10.15.19.1 sudo reboot
```

Hauria de sortir la pantalla d'entrada de GNOME. El Wi-Fi es tria al menú de dalt a la dreta.

## Ús diari

- **Botó d'engegada**: un toc apaga i bloqueja la pantalla. Al cap d'un minut el mòbil se suspèn, si no està endollat. Mantén-lo premut per apagar-lo.
- **Mantenir el dit premut** en una finestra: clic dret, o arrossegar si mous el dit.
- **Girar**: l'aplicació «Gira la pantalla».
- **Entrar al sistema de rescat**: mantén premut un botó de volum durant 3 segons quan desapareix l'avís del carregador. No té escriptori: entra-hi amb `ssh` pel cable.
- **Actualitzacions**: Fedora s'actualitza com sempre. El kernel és el d'aquest repositori, i la Mesa es queda a la seva versió, perquè la de Fedora no coneix la GPU.

## Tornar a Android

1. Entra a fastboot: amb el mòbil apagat, **Baixar volum + Engegada**.
2. Torna a posar el `boot` original a la mateixa ranura on l'has escrit, i esborra Linux:

   ```sh
   fastboot getvar current-slot          # normalment «b»
   fastboot flash boot_b ~/nord2t-work/stock/boot.img
   fastboot -w
   fastboot reboot
   ```

**No tornis a bloquejar el carregador** si no has comprovat que tot el sistema és l'original: el telèfon podria no tornar a arrencar.

## Si alguna cosa falla

| Què passa | Què pots fer |
|---|---|
| No respon de cap manera | Mantén **Engegada + Pujar volum** uns 10 segons per apagar-lo, i entra a fastboot |
| No respon a `10.15.19.1` | Prova un altre cable. Si surt `/dev/ttyACM0`, obre-hi una consola: `sudo picocom /dev/ttyACM0` |
| Arrenca el Debian en comptes de Fedora | L'última vegada, Fedora no va arribar a l'escriptori. Mira per què a `/fedora/var/log/journal` (`sudo journalctl -D /fedora/var/log/journal -e`) i torna-ho a provar amb `sudo nord2t-boot fedora` |
| Pantalla negra, però l'SSH funciona | `systemctl status nord2t-graphics`. Després d'una penjada: `sudo rm -f /var/lib/nord2t-gpu.intent` i reinicia |
| Tot va lent després d'una penjada | La velocitat del processador s'ha desactivat per seguretat. `sudo rm -f /var/lib/nord2t-cpu.intent` i reinicia |
| No se sent res | `systemctl status nord2t-audio` |
| El Wi-Fi no surt | `systemctl status nord2t-wifi` |

## Límits que no has de treure

Android protegeix el maquinari amb programes que aquí no hi són. Aquests límits els substitueixen:

- **Volum dels altaveus**, a `nord2t-audio`: pujar-lo els pot cremar.
- **2600 MHz i el fre de temperatura**, a `kernel/modules/nord2t_cpu.c`: sense el fre, els quatre nuclis potents van arribar a 100 °C en segons i el telèfon es va apagar.
- **GPU a 350 MHz**: canviar-la ha penjat altres plaques amb el mateix xip.

Més detalls a [paranys](docs/pitfalls.md) (en anglès).
