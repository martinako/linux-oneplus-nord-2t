#!/bin/sh
# SPDX-License-Identifier: MIT
# Fetches Awinic's GPL driver (v1.15.0, already ported to kernel 7.3) into the kernel tree.
# It is not copied here: 32,000 lines by others, without any change of ours.
# Usage: fetch-aw882xx.sh /path/to/linux   (after applying the patches)
set -eu
D=$1/sound/soc/codecs/aw882xx
C=64ce7bf3561bd74a4cdfac795abdf5aedcfe117e
[ -f "$D/Makefile" ] || { echo "apply the patches first" >&2; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
git -C "$T" init -q
git -C "$T" fetch -q --depth 1 --filter=blob:none https://github.com/ArmadaOS-Freedom/armadaos-freedom.git $C
git -C "$T" archive FETCH_HEAD packages/kernel/out-of-tree/aw882xx 2>/dev/null | tar x -C "$T" ||
	{ git -C "$T" sparse-checkout set packages/kernel/out-of-tree/aw882xx; git -C "$T" checkout -q FETCH_HEAD; }
cp "$T"/packages/kernel/out-of-tree/aw882xx/*.[ch] "$D/"
