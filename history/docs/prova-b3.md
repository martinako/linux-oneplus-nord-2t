# Prova B3 · Pantalla

Imatge `b3-boot.img`, SHA-256 `587461b2eb77b228a301358fc6cb3f19da25c6887387f92250c54db498ec63f5`, kernel `7.3.3-nord2t-b3+`. Construcció: `STAGE=b3 sh b/build.sh …`. Prova automàtica: `bash b/prova-b3.sh`.

**Objectiu**: que Linux escrigui a la pantalla del mòbil, fent servir el framebuffer que deixa preparat el LK.

## Com funciona

- El LK inicialitza el panell (`oplus20615_samsung_ams643ye05`, DSI en mode comanda) i deixa una imatge a `0x76e10000`.
- `simple-framebuffer` fa servir aquesta memòria com a `fb0`, i el terminal del kernel (`fbcon`) hi dibuixa el text.
- Com que el panell és en **mode comanda**, només s'actualitza quan se li envia un *trigger*. El controlador `op6893,fbkick` del kernel de base repeteix periòdicament el *trigger* que fa el LK.

## Canvis respecte de B2

| Canvi | Justificació |
|---|---|
| Nodes `framebuffer@76e10000` i `fbkick`, desactivats per defecte, a la DTS 21881 | Idèntics als de la 21651. |
| `op6893-fdt.c`: `enable_21651_display()` també s'activa amb `CONFIG_ARM64_OP6893_21881` | La funció només activa els nodes si el LK reserva `mblock-18-framebuffer` exactament a `0x76e10000`/`0x1df0000`. Són els valors que vam llegir amb root a la unitat. |

## Interpretació

| Què es veu | Què vol dir |
|---|---|
| Text de Linux (missatges del kernel) | **Èxit**: `simplefb` + `fbcon` + `fbkick` funcionen. |
| Logo congelat, però surt soroll de colors en escriure a `/dev/fb0` | El framebuffer funciona, però `fbcon` no s'hi dibuixa. |
| Logo congelat i cap canvi | `fbkick` no refresca el panell, o el node no s'ha activat (`/proc/fb` buit). |
| Pantalla negra | El panell s'ha apagat (DCS `display off`?). |

`fbkick` escriu als registres de la pantalla (DSI i *mutex*) de la mateixa manera que el LK. No toca cap tensió ni el panell més enllà de les ordres DCS `display on/off`.
