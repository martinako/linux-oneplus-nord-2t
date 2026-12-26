#!/usr/bin/env python3
"""Construeix la imatge de prova A0 per al Nord 2T a partir del boot.img de fàbrica.

Ús:
    python3 build.py BOOT_FABRICA.img INIT_ARM64 SORTIDA.img MKBOOTIMG_DIR AVB_DIR [BUSYBOX_ARM64]

- Kernel, DTB, adreces, cmdline, versió i nivell de pedaç: copiats byte a byte del boot.img de fàbrica.
- Ramdisk: substituït per un cpio newc (gzip) amb /init i els directoris dev, proc i sys.
- Capçalera AVB amb algorisme NONE a 64 MiB (mateixa mida de partició que la de fàbrica).

Comprova al final que el kernel i el DTB de la imatge nova són idèntics als de fàbrica.
"""
import gzip, hashlib, io, os, shlex, subprocess, sys, tempfile

stock, init_bin, out, mkb, avb = sys.argv[1:6]
busybox = sys.argv[6] if len(sys.argv) > 6 else None
PART_SIZE = 64 * 1024 * 1024


def run(cmd, **kw):
    return subprocess.run(cmd, check=True, text=True, capture_output=True, **kw).stdout


def newc(entries):
    """entries: llista de (nom, mode, dades)."""
    b = io.BytesIO()
    ino = 300000

    def rec(name, mode, data):
        nonlocal ino
        ino += 1
        nb = name.encode() + b"\0"
        hdr = "070701" + "".join("%08x" % v for v in (
            ino, mode, 0, 0, 1, 0, len(data), 0, 0, 0, 0, len(nb), 0))
        b.write(hdr.encode() + nb)
        b.write(b"\0" * ((4 - (110 + len(nb)) % 4) % 4))
        b.write(data)
        b.write(b"\0" * ((4 - len(data) % 4) % 4))

    for e in entries:
        rec(*e)
    rec("TRAILER!!!", 0, b"")
    return b.getvalue()


with tempfile.TemporaryDirectory() as t:
    args = run([sys.executable, f"{mkb}/unpack_bootimg.py", "--boot_img", stock,
                "--out", f"{t}/stock", "--format=mkbootimg"])
    init = open(init_bin, "rb").read()
    entries = [
        ("dev", 0o040755, b""), ("proc", 0o040555, b""), ("sys", 0o040555, b""),
        ("init", 0o100750, init),
    ]
    if busybox:
        entries += [("bin", 0o040755, b""),
                    ("bin/busybox", 0o100755, open(busybox, "rb").read()),
                    ("bin/rb", 0o120777, b"/init")]
    cpio = newc(entries)
    open(f"{t}/ramdisk", "wb").write(gzip.compress(cpio, compresslevel=9, mtime=0))

    argv = shlex.split(args.replace(f"{t}/stock/ramdisk", f"{t}/ramdisk"))
    run([sys.executable, f"{mkb}/mkbootimg.py", *argv, "--output", out])
    run([sys.executable, f"{avb}/avbtool.py", "add_hash_footer", "--image", out,
         "--partition_size", str(PART_SIZE), "--partition_name", "boot",
         "--algorithm", "NONE"])

    run([sys.executable, f"{mkb}/unpack_bootimg.py", "--boot_img", out,
         "--out", f"{t}/new", "--format=mkbootimg"])
    for part in ("kernel", "dtb"):
        a = open(f"{t}/stock/{part}", "rb").read()
        c = open(f"{t}/new/{part}", "rb").read()
        assert a == c, f"{part} diferent!"
        print(f"{part}: idèntic al de fàbrica ({len(a)} bytes)")
    new_args = run([sys.executable, f"{mkb}/unpack_bootimg.py", "--boot_img", out,
                    "--out", f"{t}/new2", "--format=mkbootimg"])
    strip = lambda s: s.replace(f"{t}/stock/", "").replace(f"{t}/new2/", "")
    assert strip(args) == strip(new_args), "paràmetres de capçalera diferents!"
    print("capçalera: mateixos paràmetres que la de fàbrica")
    print("ramdisk:", len(cpio), "bytes cpio:", ", ".join(e[0] for e in entries))
    print("mida:", os.path.getsize(out), "bytes")
    print("sha256:", hashlib.sha256(open(out, "rb").read()).hexdigest())
