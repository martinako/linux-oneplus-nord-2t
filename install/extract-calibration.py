#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Takes the default Wi-Fi calibration for board 21881 out of libcustom_nvram.so
(vendor partition of the .3102 OTA). It holds no MAC address and nothing unique to a phone.
Usage: extract-calibration.py libcustom_nvram.so WIFI"""
import hashlib, sys
SHA = "22e32e4a32a30c8f1ea550c65b0237db85b5a12f168b328d1f9ff8054f8fa8ac"
OFS = 0x1a434 - 0x1000  # stWifiCfgDefault_21881: virtual address - .data offset
b = open(sys.argv[1], "rb").read()[OFS:OFS + 6144]
if hashlib.sha256(b).hexdigest() != SHA:
    sys.exit("this library is not the one in the .3102 OTA")
open(sys.argv[2], "wb").write(b)
