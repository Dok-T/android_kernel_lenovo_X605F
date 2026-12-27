# Build, install and check

## Build on a PC

The [README](../README.md#build-the-tb-x605f-target) has the commands. Tools: clang, lld and the packages of the step "Toolchain" of [the workflow](../.github/workflows/kernel-x605f-4.19.yml), on Ubuntu 24.04.

- Two configuration files: `vendor/x605f_defconfig`, then the fragment `vendor/x605f-peripherals.config`. A build without the second one has no camera, audio or sensors.
- The ThinLTO link takes about four to five minutes on a GitHub machine without its cache.

## Continuous integration

Every push on `4.19` that changes something else than documentation (`*.md`, `docs/`) builds and publishes the kernel. A new push stops a running build.

The build stops when one of these checks fails:

check | reason
-----:|:------
45 or so options present (`KSU`, `PRONTO_WLAN` parts, `USB_CONFIGFS` users, file systems, `MMC_BLOCK_RPMB_BLKDEV`…) | a merge can drop an option without a word
`ANDROID_BINDERFS` off | the tablet would stop on the logo
no option at `=m` | the ROM has no modules for this kernel
identifiers of the device trees, six lines apart | the bootloader chooses with them
JEITA hard limit on, 0 and 55 °C, software JEITA present, battery table present | safety of the battery
charge current, CPU and GPU clock of each variant | a variant must be what its name says
no `vbmeta` node; `system` and `vendor` with `wait,verify` in the `fstab` | first mounts of Android 9
`Image.gz-dtb` is exactly the kernel then the two trees | no third tree
version string `-X605F-Dok-T`, `dokt@github` | recognise the kernel on the tablet
end of the kernel below `0x83300000` | see the [memory map](hardware.md#memory-map)
the TWRP zip installs on a test boot image, with a TWRP-like shell in QEMU | the installer writes to a partition

## Files of a release

[`latest-4.19`](https://github.com/Dok-T/android_kernel_lenovo_X605F/releases/tag/latest-4.19) always has the last build.

file | use
----:|:---
`X605F-kernel-4.19-r<number>-<commit>.zip` | TWRP zip, Lenovo clocks and charge
`…-overclock.zip` | same kernel, asks 2016 MHz for the CPU, without effect, and 650 MHz for the GPU; charge up to 3 A
`…-overclock-2208.zip` | same kernel, asks 2208 MHz for the CPU, without effect, and 700 MHz for the GPU; charge up to 3 A
`Image.gz-dtb` | kernel and both device trees, for the ROM build
`kernel.config`, `release.txt`, `SHA256SUMS`, `build.log` | configuration, commit, sums, log
`modules.tar.gz` | empty: everything is in the kernel

## Clock variants

Only the device tree changes.

- The normal table stops at 1804.8 MHz (CPU) and 600 MHz (GPU).
- **2016 MHz**: the fuses of the chip give a voltage up to this frequency.
- **2208 MHz**: no factory voltage above 2016 MHz. `cpr4-apss-regulator` continues the line of the last two voltages, up to 1.065 V, the limit of the platform. It can run hot or damage data.
- **The CPU does not go faster with either of them.** Measured on a TB-X605F with r46, with the cycle counter: the register of the PLL takes the value (`L` = 115, so 2208 MHz) and the cores still run at 1804 MHz. The chip limits itself, whatever the voltage. Only the fraction of the PLL has an effect: 1814 MHz at most, 0.5 % more, and no variant uses it. Applications show the frequency that was asked, not the real one.
- What stays in these zips: the higher charge current, and the GPU clock, whose real speed was not measured.
- The three trees of a model have the same identifiers. Never put two in an image.

## Install

1. Unlocked bootloader, TWRP, battery charged. Copy the backup of `boot` to a PC.
2. Install the zip in TWRP. It works with the Lenovo ROM and with LineageOS.

The installer:

1. checks the model and its own sums, then saves `boot` in `X605F-boot` (microSD or internal storage), and stops if it cannot;
2. replaces the kernel, keeps the ramdisk, and sets `androidboot.usbconfigfs=true`;
3. opens the new image again and compares the kernel and the ramdisk before it writes;
4. writes, reads back, and puts the old image back if they differ.

To go back: `Install`, `Install Image`, the saved file, `Boot`.

> **Encrypted Lenovo ROM**: the code that reads its data (`req-crypt` with the engine of the eMMC) was never tried on a tablet. Keep a backup. If Android offers to erase the data, refuse, and put the old image back.

## Know which kernel runs

```bash
adb shell cat /proc/version
```

The end of the version is the commit: `-X605F-Dok-T-g3847773c5f…`.

## Read a crash

After a panic the tablet starts TWRP, with a warm reset that keeps the memory:

```bash
adb shell cat /sys/fs/pstore/console-ramoops-0 > crash.txt
```

The log is at `0x83300000`, an area that the 3.18 kernel of TWRP also reserves. It is not compressed, because that kernel cannot read the format of 4.19. A cold start erases it.

## QEMU

```bash
qemu-system-aarch64 -M virt,gic-version=3,virtualization=on -cpu cortex-a53 -m 1024 -nographic -kernel Image -initrd test.cpio.gz -append "console=ttyAMA0"
```

- `gic-version=3` and `virtualization=on` are needed: the kernel has no driver for the default controller, and `is_scm_armv8()` makes a secure call at the start.
- A test kernel with `CONFIG_USB_DUMMY_HCD` tests the USB gadgets. Do not add it to the published configuration.
- There is no GPU, modem, charger or LED of the tablet. A time measured in QEMU only compares two kernels.
