#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Packs a kernel into a boot image that the Nord 2T's bootloader (LK) accepts.

Usage: pack.py STOCK_BOOT.img Image.gz OUTPUT.img MKBOOTIMG_DIR AVB_DIR

Same layout as MT6891-Mainline (docs-op6893, OP6893-LK-DTB.md):
- v2 header, addresses, command line, versions and the **stock DTB**: taken from
  the stock boot.img. LK needs its own DTB and DTBO, and they are left alone;
- kernel: our Image.gz, with the board's DTB and the initramfs built in;
- external ramdisk: an empty newc cpio (gzip);
- AVB footer with algorithm NONE, at 64 MiB.

At the end it checks that the DTB and header are the stock ones and the kernel is ours.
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
assert k[:2] == b"\x1f\x8b", "the kernel must be an Image.gz"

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
    print("dtb: identical to stock")
    assert open(f"{t}/new/kernel", "rb").read() == k
    print("kernel: our Image.gz (%d bytes)" % len(k))
    norm = lambda s, d: s.replace(f"{t}/{d}/", "")
    assert norm(new_args, "new") == norm(args, "stock"), "the header differs"
    print("header: same parameters as stock")

print("size:", os.path.getsize(out))
print("sha256:", hashlib.sha256(open(out, "rb").read()).hexdigest())
