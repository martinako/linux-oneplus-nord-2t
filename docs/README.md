# Technical documentation

One page per component: how it works now, the problems found and their solutions, how to check it, and what is left.

| Page | What is in it |
|---|---|
| [pitfalls.md](pitfalls.md) | **Start here if you are porting Linux to another MT6893 phone.** Everything that hangs, heats up or misleads |
| [boot.md](boot.md) | Bootloader, boot image, initramfs, choice of system |
| [display.md](display.md) | Panel refresh, tearing, brightness, stalls |
| [touch.md](touch.md) | Touchscreen |
| [gpu.md](gpu.md) | Panfrost, Mesa, DRM screen |
| [cpu.md](cpu.md) | Speed, voltage, temperature, idle |
| [wifi.md](wifi.md) | MT6635 Wi-Fi |
| [bluetooth.md](bluetooth.md) | MT6635 Bluetooth |
| [audio.md](audio.md) | Speakers |
| [battery-charging.md](battery-charging.md) | Fuel gauge, charger, consumption |
| [suspend.md](suspend.md) | Suspend and the power button |
| [vibration.md](vibration.md) | Haptic motor |
| [desktop.md](desktop.md) | GNOME on a 6.4" touchscreen |
| [firmware.md](firmware.md) | Files from the manufacturer that you must extract yourself |
| [development.md](development.md) | Repository layout, kernel patches, debugging |
| [camera.md](camera.md) | Camera bring-up notes (MT6893 sensors, libcamera/GPU ISP, AF, docs) |
| [history.md](history.md) | How the port was made, from the first audit to Fedora ([català](historia.ca.md)) |

Everything was measured on **one** phone. *Hypothesis* marks what is a guess and not a measurement.

"LK" is the phone's bootloader (Little Kernel). "Vendor code" is the kernel source that OnePlus publishes for this phone.
"21651" and "20615" are other boards with the same chip that MT6891-Mainline supports; the Nord 2T is `21881`.
