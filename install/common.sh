# SPDX-License-Identifier: MIT
# Shared functions and paths, loaded by the other scripts.
# shellcheck shell=bash disable=SC2034
set -euo pipefail
REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
WORK=${WORK:-$HOME/nord2t-work}
PHONE=${PHONE:-10.15.19.1}
PHONE_USER=${PHONE_USER:-user}
say() { echo "[$(date +%T)] $*"; }
die() { echo "STOPPED: $*" >&2; exit 1; }
need() { local p; for p; do command -v "$p" >/dev/null || die "missing tool: $p (see the requirements in GUIDE.md)"; done; }
trap 'echo "STOPPED at $(basename "$0"), line $LINENO" >&2' ERR
mkdir -p "$WORK"
