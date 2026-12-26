# Com es va fer aquest port

*[English](history.md)*

El camí d'un mòbil amb Android de fàbrica fins a Fedora amb GNOME, pas a pas. Va durar unes dues setmanes, del 14 al 26 de desembre de 2026.
Les notes, els scripts i els registres de proves de les primeres etapes es conserven tal com eren, en català, a [`history/`](../history).

La feina es va fer amb eines d'IA: Codex i ChatGPT per a l'anàlisi inicial i les revisions, Claude en un xat per a l'auditoria i les etapes A0 a B4,
i Claude Code al portàtil, amb el mòbil connectat per USB, de B4 fins al sistema acabat.

## Normes que es van mantenir fins al final

- **Un canvi petit i comprovable a cada prova.** Cada prova tenia un objectiu, una manera de distingir l'èxit del fracàs i una manera de tornar enrere.
- **Cada afirmació diu d'on surt**: d'aquest mòbil, d'un altre Nord 2T, d'una altra placa MT6893, del codi oficial o d'una hipòtesi.
- **No s'escriu res al mòbil sense còpia de seguretat i sense manera de recuperar-lo.** El bootloader, `nvram`, `nvdata`, `persist` i `proinfo` no es van tocar mai.

## 1. Auditoria (14 de desembre, sense tocar res)

Un estudi, només de lectura, del codi i la documentació públics, per decidir si era possible i com fer-ho.
[`history/docs/auditoria-fase1.md`](../history/docs/auditoria-fase1.md)

- **No hi havia cap prova pública que un kernel Linux no-Android hagués arrencat en un Nord 2T.** El més proper eren plaques germanes amb el mateix xip
  (realme GT Neo, projectes OPlus 20615 i 21651), que funcionen amb [MT6891-Mainline](https://github.com/MT6891-Mainline/linux), i feien servir el bootloader de realme, no el d'OnePlus.
- Dades d'un altre propietari d'un Nord 2T ([esp0xdeadbeef/oneplus-nord2t-karen](https://github.com/esp0xdeadbeef/oneplus-nord2t-karen)):
  `fastboot boot` no executa res en aquest mòbil (torna amb `lk_crash`) i el kernel de fàbrica no té `kexec`, però una imatge escrita a `boot_b` sí que arrenca.
- Dues vies possibles: **A**, mantenir el kernel 4.19 de fàbrica i canviar només el que s'executa després; **B**, fer funcionar el kernel modern de MT6891-Mainline (7.3) amb la placa del Nord 2T.
  Pla: provar primer A, per saber si el bootloader accepta les nostres imatges; anar cap a B a la llarga.
- L'anàlisi prèvia tenia errors (branca i configuració del kernel equivocades, el mesurador de bateria mal interpretat, el nom d'una placa equivocat). Es van corregir, i l'auditoria mateixa es va tornar a revisar.

## 2. Desbloqueig, root i còpia de seguretat (14 de desembre)

- Firmware actualitzat a `CPH2399_14.0.0.3102(EX01)`; es va comprovar l'MD5 de l'OTA completa i se'n van extreure les imatges `boot`, `dtbo` i `vbmeta`.
  Una primera còpia per ADB va arribar malmesa: cal comprovar sempre l'MD5 després d'un `adb pull` gran.
- Bootloader desbloquejat (això esborra el mòbil) i root amb Magisk a `boot_b`.
- **Còpia de seguretat de totes les particions** amb dades úniques (IMEI, calibratge) o de la cadena d'arrencada. És privada i no és en aquest repositori.
- Amb root es va llegir la memòria que reserva el bootloader: la zona `pstore` (`0x48090000`, `0xe0000`) i el framebuffer (`0x76e10000`)
  són **exactament** el que espera el kernel de MT6891-Mainline. Això va treure el bloqueig principal de la via B.

Dades del mòbil: [`history/docs/dispositiu.md`](../history/docs/dispositiu.md)

## 3. A0 i A0.1: el nostre `/init` amb el kernel de fàbrica (14 de desembre)

[`history/docs/prova-a0.md`](../history/docs/prova-a0.md), codi a [`history/a0`](../history/a0)

- **A0**: el kernel i el *device tree* de fàbrica, byte per byte, amb un ramdisk que només conté el nostre `/init`, escrit en C.
  Munta els sistemes de fitxers bàsics, crea un port sèrie USB amb configfs, escriu "viu" cada 2 segons i reinicia a fastboot al cap de 120 s.
  **Va funcionar**: el bootloader accepta una imatge amb el nostre ramdisk, i el nostre codi s'executa.
- **A0.1**: s'hi va afegir un BusyBox estàtic, i el port USB es va convertir en un **shell interactiu**. És l'avantpassat de l'actual shell de rescat.
- **A1** (compilar el kernel 4.19 de fàbrica a partir del codi d'OnePlus) el va preparar Codex, però es va aparcar: la via B va funcionar abans.

## 4. Via B: el kernel modern

Es va afegir la placa del Nord 2T (`21881`) a MT6891-Mainline, partint de la placa 21651. Scripts: [`history/b`](../history/b)

| Etapa | Data | Objectiu | Resultat |
|---|---|---|---|
| **B1** | 14 des. | Primera arrencada de Linux 7.3.3, amb el shell d'A0.1 | **Va funcionar**: USB, emmagatzematge UFS, 8 CPU, sensors tèrmics, reinici a fastboot |
| **B2** | 24 des. | Llegir la bateria | **Va funcionar**. La bateria té **dues cel·les en sèrie** (8,4 V, no 4,2 V); la primera prova es va aturar per un límit de seguretat pensat per a una sola cel·la, que era una falsa alarma. El carregador carrega pel seu compte, a poc a poc (~286 mA), sense control de programari |
| **B3** | 24 des. | Text a la pantalla, amb la imatge que deixa el bootloader | **Es va penjar**. Una versió de diagnòstic (B3a) va mostrar que el framebuffer anava bé i que la peça que refresca el panell (`fbkick`) causava la penjada. Aparcat |
| **B4** | 24 des. | Debian a la partició `userdata`, amb SSH per USB | Android esborrat a propòsit. El primer intent va acabar al shell de rescat: no trobava el Debian |

Problemes pel camí: la consola per USB repetia ordres (el ModemManager del PC sondejava el port); un script va convertir `/dev/ttyACM0` en
un fitxer normal quan el mòbil no estava endollat; reutilitzar una carpeta de compilació deixava un *device tree* antic dins el kernel.

## 5. De Debian a Fedora amb GNOME (24-26 de desembre)

En aquest punt la feina va passar a **Claude Code al portàtil**, que podia parlar directament amb la consola del mòbil en lloc de fer-ho copiant i enganxant.
El kernel va passar de l'etapa b4 a la b28. Per ordre, aproximadament:

1. **B4 arreglat**: l'initramfs feia servir `grep` i `cut` abans que BusyBox els hagués creat. El Debian va arrencar, amb SSH per USB.
2. **Temps d'arrencada** de 50 s a 4 s, deixant de posar el port USB com a última consola. Vegeu [boot.md](boot.md).
3. **Pantalla**: la penjada venia del refresc genèric del panell. Repetir només el *trigger* de fotograma del bootloader, com a la placa 21651, ho va arreglar.
   Una congelació posterior, al cap d'hores, venia de memòria que el bootloader fa servir però no reserva. Vegeu [display.md](display.md).
4. **Tàctil, GPU (Panfrost) i velocitat de la CPU**: el bootloader deixa els nuclis grans a 730 MHz; un controlador petit els apuja, amb una protecció tèrmica ràpida
   després que arribessin a 100 °C. Vegeu [touch.md](touch.md), [gpu.md](gpu.md) i [cpu.md](cpu.md).
5. **Wi-Fi, Bluetooth i altaveus**, amb el firmware tret de l'actualització oficial. Vegeu [wifi.md](wifi.md), [bluetooth.md](bluetooth.md) i [audio.md](audio.md).
6. **Escriptori**: primer va ser Debian amb XFCE; Fedora 45 amb GNOME va resultar millor per a la pantalla tàctil, i Debian es va quedar com a sistema de rescat. Vegeu [desktop.md](desktop.md).
7. **Suspensió** (un 5 % de bateria per hora, aproximadament) i **vibració**. Vegeu [suspend.md](suspend.md) i [vibration.md](vibration.md).

Després la feina es va separar en pedaços nets i scripts d'instal·lació, i es va publicar com aquest repositori.

## Què hi ha a `history/`

| Carpeta | Contingut |
|---|---|
| `history/docs` | L'auditoria, les dades del mòbil, l'encàrrec a Codex per a A1 i una pàgina per prova (A0, B1-B4) |
| `history/registres` | Registres de proves, un per sessió, amb el que es va veure i les conclusions |
| `history/a0` | El `/init` en C i l'script que construeix la imatge A0 a partir de la de fàbrica |
| `history/a1` | Configuració del kernel de fàbrica `.3102`, llegida del mòbil |
| `history/b` | Scripts de compilació i empaquetat, el primer *device tree* i pedaç de la placa, i els scripts de prova de B2-B4 |

Aquests fitxers mostren com estaven les coses a cada moment, errors inclosos. Per instal·lar, fes servir la [GUIA.ca.md](../GUIA.ca.md), no aquests scripts.
