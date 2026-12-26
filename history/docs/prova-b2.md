# Prova B2 · Lectura de la bateria (només lectura)

Imatge `b2-boot.img`, SHA-256 `748b9a575e0db57deee8ae4a7e81f70b0ecdee940868d8f502e1260016fb54c8`, kernel `7.3.3-nord2t-b2+`. Construcció: `STAGE=b2 sh b/build.sh …`.

**Objectiu**: que el kernel modern **vegi la bateria**: percentatge, tensió, corrent, temperatura i estat de càrrega. Així sabrem què fa el maquinari quan Linux està en marxa i el mòbil està endollat.

**El que B2 no fa**: no controla la càrrega. El xip carregador del Nord 2T és un **MP2650** (`oplus,mp2650-charger@5c` a `i2c11` segons el codi oficial), i el kernel de base només en té el mode OTG. Amb B1 i B2, el MP2650 funciona amb la configuració que li deixa el LK i amb els seus valors per defecte. B2 serveix per **mesurar** aquest comportament abans de decidir com controlar-lo (B2b).

## Canvis respecte de B1

| Canvi | Origen |
|---|---|
| Bus I²C per GPIO a les potes 124 (SCL) i 125 (SDA), amb el mesurador `ti,bq28z610` a `0x55` | Codi oficial 21881: `bq27541-battery@55` amb `qcom,batt_bq28z610` a `i2c7`, potes `GPIO124__FUNC_SCL7` / `GPIO125__FUNC_SDA7`. Són les mateixes potes i la mateixa adreça que la placa 21651, que ja ho fa funcionar així. |
| `CONFIG_I2C_GPIO`, `CONFIG_BATTERY_BQ27XXX`, `CONFIG_BATTERY_BQ27XXX_I2C` | Controladors de base |
| Sense `monitored-battery` | El controlador no escriu cap paràmetre al mesurador |
| `LOCALVERSION=-nord2t-b2` | Per identificar el kernel |

El controlador `mt6360-chg` continua **desactivat** a propòsit. Al Nord 2T, qui carrega és el MP2650, i activar el carregador del MT6360 podria canviar-ne la configuració.

## Procediment

Com B1, amb `b2-boot.img`. Abans, `sudo systemctl stop ModemManager`.

```bash
cd ~/nord2t
gunzip -k b2-boot.img.gz && sha256sum -c b2-boot.img.sha256
adb reboot bootloader
fastboot getvar current-slot        # b
fastboot flash boot_b b2-boot.img
fastboot reboot
```

Consola (finestra 1: `sudo stty -F /dev/ttyACM0 raw -echo; sudo cat /dev/ttyACM0`). Des de la finestra 2:

```bash
printf '\003\n' | sudo tee /dev/ttyACM0 >/dev/null
echo 'uname -r; ls /sys/class/power_supply' | sudo tee /dev/ttyACM0 >/dev/null
echo 'cd /sys/class/power_supply/*; for f in status capacity voltage_now current_now temp charge_full charge_full_design cycle_count health; do echo $f=$(cat $f); done; cd /' | sudo tee /dev/ttyACM0 >/dev/null
```

Repetir l'última ordre **3 vegades amb 1 minut de diferència**, amb el mòbil endollat al PC.

## Com interpretar-ho

| Valor | Esperat | Atura't si |
|---|---|---|
| `temp` (dècimes de °C) | 200–400 | **> 450** (45 °C) |
| `voltage_now` (µV) | 7 000 000 – 8 870 000 | **> 8 900 000**. La bateria és de **2 cel·les en sèrie** (`qcom,vbatt_num = <2>`), i el fabricant limita cada cel·la a 4 438 mV, és a dir 8 876 mV en total. |
| `current_now` (µA; positiu = carrega) | fins a ~500 000 amb un port USB de PC | sostingut **> 2 000 000** |
| `status` | `Charging` o `Not charging` | — |
| `capacity` | similar al que mostra Android | — |

Si alguna lectura passa d'un llindar: `rb`, restaurar `boot_b` i desendollar.

## Tornar enrere

`echo rb | sudo tee /dev/ttyACM0` → fastboot →

```bash
fastboot flash boot_b magisk_patched.img
fastboot reboot
sudo systemctl start ModemManager
```

Per comparar, des d'Android amb root:

```bash
adb shell "dumpsys battery | grep -E 'level|voltage|temperature|status'"
```
