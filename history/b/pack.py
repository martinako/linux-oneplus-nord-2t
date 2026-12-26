#!/usr/bin/env python3
"""Empaqueta un kernel MT6891-Mainline (via B) per a la ranura boot del Nord 2T.

Ús:
    python3 pack.py BOOT_FABRICA.img Image.gz SORTIDA.img MKBOOTIMG_DIR AVB_DIR

Mateix esquema que el de MT6891-Mainline (docs-op6893, OP6893-LK-DTB.md):
- capçalera v2, adreces, cmdline, versió, pedaç i **DTB de fàbrica**: copiats del
  boot.img de fàbrica. El LK necessita el seu DTB i el seu DTBO, i no s'hi toca;
- kernel: el nostre Image.gz, amb la DTB de la placa i l'initramfs integrats;
- ramdisk extern: un cpio newc buit (gzip);
- capçalera AVB NONE a 64 MiB.

Al final comprova que el DTB i la capçalera són els de fàbrica i que el kernel és el nostre.
"""
import gzip, hashlib, os, shlex, subprocess, sys, tempfile

stock, kernel, out, mkb, avb = sys.argv[1:6]
PART_SIZE = 64 * 1024 * 1024


def run(cmd):
    return subprocess.run(cmd, check=True, text=True, capture_output=True).stdout


def empty_cpio():
    name = b"TRAILER!!!\0"
    hdr = ("070701" + "%08x" * 13 % (0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, len(name), 0)).encode()
    rec = hdr + name
    rec += b"\0" * ((4 - len(rec) % 4) % 4)
    return rec + b"\0" * ((512 - len(rec) % 512) % 512)


k = open(kernel, "rb").read()
assert k[:2] == b"\x1f\x8b", "el kernel ha de ser Image.gz"

with tempfile.TemporaryDirectory() as t:
    args = run([sys.executable, f"{mkb}/unpack_bootimg.py", "--boot_img", stock,
                "--out", f"{t}/stock", "--format=mkbootimg"])
    open(f"{t}/ramdisk", "wb").write(gzip.compress(empty_cpio(), 9, mtime=0))
    argv = shlex.split(args.replace(f"{t}/stock/kernel", kernel)
                       .replace(f"{t}/stock/ramdisk", f"{t}/ramdisk"))
    run([sys.executable, f"{mkb}/mkbootimg.py", *argv, "--output", out])
    run([sys.executable, f"{avb}/avbtool.py", "add_hash_footer", "--image", out,
         "--partition_size", str(PART_SIZE), "--partition_name", "boot",
         "--algorithm", "NONE"])

    new_args = run([sys.executable, f"{mkb}/unpack_bootimg.py", "--boot_img", out,
                    "--out", f"{t}/new", "--format=mkbootimg"])
    assert open(f"{t}/new/dtb", "rb").read() == open(f"{t}/stock/dtb", "rb").read()
    print("dtb: idèntic al de fàbrica")
    assert open(f"{t}/new/kernel", "rb").read() == k
    print("kernel: el nostre Image.gz (%d bytes)" % len(k))
    norm = lambda s, d: s.replace(f"{t}/{d}/", "")
    assert norm(new_args, "new") == norm(args, "stock"), "capçalera diferent"
    print("capçalera: mateixos paràmetres que la de fàbrica")

print("mida:", os.path.getsize(out))
print("sha256:", hashlib.sha256(open(out, "rb").read()).hexdigest())
