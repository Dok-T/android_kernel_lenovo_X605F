# Technical documentation of the TB-X605F kernel 4.19

Linux 4.19.325 for the Lenovo Tab M10 TB-X605F (Wi-Fi, Snapdragon 450 SDA450) and TB-X605L (4G, SDM450), with the PMI8950 power chip. These pages describe what this branch adds to the MSM8953 kernel it comes from. The ROM has [its own pages](https://github.com/Dok-T/android_device_lenovo_X605F/tree/lineage-16.0/docs).

page | content
----:|:-------
[hardware.md](hardware.md) | GPIOs, LED, display, touch, charge, sensors, memory map
[usb.md](usb.md) | USB host (OTG), USB gadget, defects and fixes
[drivers.md](drivers.md) | what is compiled in: USB adapters, controllers, discs, file systems, KSM, KernelSU
[fixes.md](fixes.md) | problems met with this port, how the cause was found, the fix
[security.md](security.md) | CVE fixes, choices and limits
[build.md](build.md) | build, checks, clock variants, installation, publication
[revisions.md](revisions.md) | content of each published kernel, r23 to r48

**Confirmed** means seen on a real TB-X605F. **Tested in QEMU** means run in an emulator with this kernel. **Compiled** means only built, or read in the code.

## State on 27 December 2026

part | state
----:|:-----
Start of Android 9 and 10, display, GPU, touch | confirmed
Internal Wi-Fi, Bluetooth, sound, headphones, FM radio | confirmed
Cameras, video recording and playback | confirmed
Three LED colours, red LED levels | confirmed
MTP, ADB | confirmed
CPU overclock | not possible: the chip stays at 1804 MHz, measured. The zips only change the GPU and the charge. See [build.md](build.md#clock-variants)
Charge with the Lenovo limits | confirmed for 5 V, 2 A from a USB-C charger. Quick Charge not measured
Fixes of the stop on the logo and of the busy `/data` (r40) | tested in QEMU
USB host | does not work up to r47. Fixed in r48, compiled only
USB gadget of the ROM tools | tested in QEMU
USB Wi-Fi, Ethernet, controllers, disc drives | compiled; the disc path was tested in QEMU with a virtual drive
Flash of the front camera | driver tested in QEMU. No light seen on the tablet yet
TB-X605L | never tried
