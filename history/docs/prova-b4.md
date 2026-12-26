# Prova B4 · Debian a la partició userdata

**Decisió del propietari (24-12-2026)**: es fa servir `userdata` (~119 GB) per a Debian. **Android deixa d'arrencar** fins que s'esborri la partició (`fastboot -w`). Fastboot, el LK i les còpies de seguretat no es toquen.

Imatge `b4-boot.img`, SHA-256 `fcffea7b5cb44b08e911f04a53e22dc74eaccfdf2e219d3e2f86e6bc6d09f540`, kernel `7.3.3-nord2t-b4+`.

## Peces

| Peça | Fitxer | Què fa |
|---|---|---|
| Kernel B4 | `b/b4/config-b4` | B2 (bateria) + el que necessita systemd: cgroups, namespaces, autofs, BPF, seccomp, ACL, `IKCONFIG_PROC`. Sense `fbkick` (B3 pendent). Registre del kernel per `ttyGS0`. |
| initramfs | `b/b4/init` | Busca la partició amb `PARTNAME=userdata`, la munta en ext4 i fa `switch_root` a `/sbin/init`. Si no hi ha Debian, passa al rescat d'A0.1 (shell per USB). |
| Debian | `b/b4/fes-debian.sh` | `debootstrap` de Debian `trixie` arm64 al PC: ext4 de 6 GB amb l'etiqueta `nord2t-root`, que s'amplia sola el primer cop. Usuari `user` amb `sudo`, SSH, gadget USB ECM+ACM, `systemd-networkd` amb `10.15.19.1/24` i servidor DHCP. |
| Prova | `b/b4/prova-b4.sh` | Flasheja `userdata` i `boot_b`, i espera el gadget `NORD2T-DEBIAN` i el ping a `10.15.19.1`. |

## Entrar al Debian

```bash
ssh user@10.15.19.1
```

El PC rep una adreça per DHCP a la interfície USB. Consola sèrie de reserva: `/dev/ttyACM0`, amb `serial-getty@ttyGS0`.

## Tornar a Android

```bash
# des de fastboot (Baixar volum + Engegada)
fastboot flash boot_b magisk_patched.img
fastboot -w          # esborra userdata (el Debian)
fastboot reboot
```
