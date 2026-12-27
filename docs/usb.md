# USB

One USB 2.0 controller (`dwc3-msm`), high speed at most. The port is a host for a keyboard or a drive, or a device for a PC.

## Host (OTG): no charge from our own VBUS

State: compiled in r48, not tried on the tablet.

**Symptoms** up to r47: an empty OTG adapter shows the tablet as charging, a keyboard stays dark, no device is found.

**Cause.** On most Qualcomm boards the PMI8950 feeds VBUS itself. Here an external boost does it (GPIO 12), as Lenovo designed. The charger sees 5 V on its input `USBIN` and takes them for a charger. Then:

1. Android shows a charge;
2. the charger draws its current from the boost, which the battery itself feeds, so little is left for the device;
3. the detection of the charger type puts the USB PHY in high impedance and turns it off while the host starts: nothing can be found.

Lenovo 3.18 has a flag for this (`g_boost_en_flag`), exported by `dwc3-msm`: its charger skips two interrupts while the boost is on. The port of the GPIOs (`0c1296c5d0`) had left this out.

**Fix** (`e44cb08fcb`). No flag between two drivers: the charger driver already has a regulator made for boards with an external supply, `smbcharger_external_otg`.

- `x605f-peripherals.dtsi` declares it and gives it to the USB controller as `vbus_dwc3-supply`.
- `dwc3_otg_start_host()` enables this regulator **before** the boost. It suspends the USB charge path.
- With the new property `lenovo,ext-otg-ignore-usbin`, `is_usb_present()` answers no, and the handlers `usbin_uv_handler()` and `src_detect_handler()` do nothing while the regulator is on.
- When the host stops, the boost goes off, the regulator too, and the charger reads its input again.

Without the property, nothing changes for the other boards.

GPIO | host on | host off
----:|:--------|:--------
12, boost | 1 | 0
45, pogo supply | 1 | 0
13, Type-C charge path (active low) | 1 | 0

**What to look for** with an adapter and a keyboard:

```bash
adb shell su -c 'dmesg | grep -i -e dwc3 -e smbcharger -e "usb 1-"; cat /sys/class/power_supply/battery/status'
```

`usb 1-1: new … USB device` means that the port works. The status must not be `Charging`. A drive that takes more current than the boost gives needs a powered hub.

## Gadget: the tablet as a USB device

Android drives the port through configfs. The kernel has no `android_usb` gadget, so the ROM must start with `androidboot.usbconfigfs=true`.

### Removing a second gadget broke the first one

Fixed in r48 (`7886837c57`), tested in QEMU.

- All the `android%d` devices have the number 0:0, and `device_destroy()` finds a device by its number. Removing the second gadget removed `android0`, which Android watches for the state of the port. MTP and ADB then never came back.
- The first function device (`f_ncm` for example) had the number 0:0 too, so it could be the one removed.
- `gadgets_drop()` freed the gadget, then read it.

The device of the gadget itself is now unregistered, the functions are numbered from 1, the pending work is stopped first, and the last reference is dropped at the end.

### Webcam

`da0f3cc524`. The kernel this one comes from announces 20 camera controls, for a Qualcomm application that the tablet does not have. The PC asks about each and gets errors. Only the two of the mainline driver stay: automatic exposure mode and brightness.

### CD drive with a DVD image

`1785f57c54`. The emulated CD stopped at 256 minutes, about 2.3 GB, which is the limit of the minute:second:frame addresses. A PC reads by block number. The whole image is now offered, and only the old address format is limited. The last block of a 4 GB image is read in the test.

## Test without the tablet

`CONFIG_USB_DUMMY_HCD` links a gadget to a host in the same machine. In QEMU: `-M virt,gic-version=3,virtualization=on -cpu cortex-a53`; without `virtualization=on` the kernel stops in `is_scm_armv8()`. `dummy_hcd` has no isochronous transfer: the webcam test needs a private change, which does not belong in this branch. The ROM tools pass 56 checks of 56. The charger and the boost do not exist in QEMU, so the host fix can only be proven on the tablet.
