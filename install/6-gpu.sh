#!/bin/bash
# SPDX-License-Identifier: MIT
# Step 6: builds, on the phone, Fedora's Mesa with the Mali-G77, and makes Fedora the system that starts.
. "$(dirname "$0")/common.sh"
T=$PHONE_USER@$PHONE
say "Building Mesa on the phone. It takes a while: keep it plugged in."
ssh -t "$T" 'cd ~/nord2t-package && sudo bash device/mesa-g77.sh Fedora-Container-Base-Generic-*.oci.tar.xz && sudo nord2t-boot fedora' || die "see the messages above"
say "Done. Restart it with: ssh -t $T sudo reboot"
