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
`…-overclock.zip` | same kernel, GPU 650 MHz, charge up to 3 A
`…-overclock-gpu700.zip` | same kernel, GPU 700 MHz, charge up to 3 A
`Image.gz-dtb` | kernel and both device trees, for the ROM build
`kernel.config`, `release.txt`, `SHA256SUMS`, `build.log` | configuration, commit, sums, log
`modules.tar.gz` | empty: everything is in the kernel

## Clock variants

Only the device tree changes: the GPU clock (650 or 700 MHz instead of 600) and the [charge current](hardware.md#charge). The real speed of the GPU has not been measured yet.

### Why the CPU stays at 1804.8 MHz

- Up to r48, two zips asked for 2016 and 2208 MHz. Measured on a TB-X605F with r46, with the cycle counter: the register of the PLL takes the value (`L` = 115, so 2208 MHz) and the cores still run at 1804 MHz. The chip limits itself, whatever the voltage. The [mainline driver](https://github.com/msm8953-mainline/linux/blob/7.1.3/main/drivers/clk/qcom/apcs-msm8953.c) says the same: "CPU PLLs on those SoCs are clamping L value internally".
- These zips asked for a higher voltage for nothing, so more heat. Applications showed the frequency that was asked, not the real one. They were removed in r49.
- The fraction of the PLL gives 1814 MHz, 0.5 % more. It was only tried for less than 100 ms, with the cores moved to another clock. It cannot change while the cores use the PLL: the mainline driver refuses it ("clock needs to be gated"), and this kernel changes the speed with the cores on the PLL. Not worth the risk of a hang.

The three trees of a model have the same identifiers. Never put two in an image.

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
