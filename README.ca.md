# Linux al OnePlus Nord 2T

[English](README.md) · **Català**

**Fedora 45 amb GNOME, natiu en un OnePlus Nord 2T**, amb un kernel Linux 7.3 i sense Android a sota. El mòbil arrenca directament a l'escriptori i es fa servir com un ordinador petit, amb el dit o amb teclat i ratolí Bluetooth.

![OnePlus Nord 2T amb Fedora 45 i GNOME, amb fastfetch al terminal](images/fedora.jpg)

No és un emulador, ni Termux, ni un contenidor a dins d'Android. El carregador d'arrencada d'OnePlus engega el nostre kernel, i el kernel engega Fedora des de la memòria interna.

> [!WARNING]
> S'ha provat en **un sol telèfon**. Instal·lar-ho **ho esborra tot**, i un error pot deixar el mòbil inservible. No hi ha trucades, dades mòbils ni càmeres. Llegeix primer la [guia](GUIA.ca.md) sencera.

## Què funciona

| | | |
|---|---|---|
| Arrencada, emmagatzematge, USB | ✅ | Des de `boot_b`, amb el carregador original. Xarxa i SSH pel cable |
| Pantalla | ✅ | 60 Hz sense talls, brillantor |
| Tàctil | ✅ | També amb la pantalla girada |
| GPU | ✅ | Mali-G77 amb Panfrost, fixa a 350 MHz |
| Processador | ✅ | 8 nuclis, fins a 2600 MHz, amb fre de temperatura i repòs profund |
| Wi-Fi i Bluetooth | ✅ | MediaTek MT6635 |
| Altaveus | ✅ | Tots dos, amb el volum limitat |
| Suspensió | ✅ | Al cap d'un minut amb la pantalla apagada; el desperta el botó d'engegada. Gasta un 5 % de bateria per hora, aproximadament |
| Bateria | ✅ | Unes 7 hores amb la pantalla encesa |
| Càrrega | ⚠️ | Lenta (300 mA) i sense control des de Linux |
| Vibració | ⚠️ | Només amb una ordre al terminal |
| Micròfon | ✅ | Micròfon principal, visible al PipeWire i als ajustos d'àudio de l'escriptori |
| Gir automàtic, vídeo per maquinari | ❌ | |
| Trucades, dades mòbils, càmeres, GPS | ❌ | No s'hi ha treballat |

## Instal·lació

Cal un OnePlus Nord 2T `CPH2399` amb el microprogramari `14.0.0.3102(EX01)` i un ordinador amb Ubuntu o Debian. Segueix la **[guia d'instal·lació](GUIA.ca.md)**, que també explica com tornar a Android.

No hi ha cap imatge per baixar. El kernel necessita fitxers dels fabricants, i els scripts els treuen de l'actualització oficial.

## El vols portar a un altre mòbil?

La documentació tècnica és en anglès:

- **[Paranys](docs/pitfalls.md)**: què es penja, s'escalfa o enganya amb aquest xip (MT6893, Dimensity 1200/1300).
- **[Documentació per components](docs/README.md)**: com funciona cadascun, què va fallar i per què.
- **[Pedaços del kernel](kernel/patches)**, separats per temes, sobre MT6891-Mainline.
- **[Com es va fer](docs/historia.ca.md)**: el camí d'Android de fàbrica fins a Fedora, pas a pas, amb els primers scripts i registres de proves.

Ho has provat, o has fet funcionar alguna cosa més? Mira [CONTRIBUTING.md](CONTRIBUTING.md) (en anglès).

## Agraïments

- [MT6891-Mainline](https://github.com/MT6891-Mainline/linux): el kernel que hi ha a la base. Sense ell no hi hauria projecte
- [OnePlus](https://github.com/OnePlusOSS), pel codi publicat del kernel original
- [ArmadaOS Freedom](https://github.com/ArmadaOS-Freedom/armadaos-freedom), pel controlador dels altaveus en kernels nous
- Fedora, Debian, GNOME, Panfrost i Mesa

Fet per [@martinako](https://github.com/martinako) amb l'ajuda d'eines d'IA (Claude, Codex i ChatGPT).

## Llicència

[MIT](LICENSE), excepte els pedaços, la configuració i els mòduls del kernel (`kernel/patches`, `kernel/config`, `kernel/modules`), que són [GPL-2.0](LICENSES/GPL-2.0.txt), com Linux.

Aquest projecte no té cap relació amb OnePlus, MediaTek ni Fedora.
