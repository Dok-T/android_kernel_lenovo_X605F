# Lenovo Tab M10 Wi-Fi TB-X605F · Linux 4.19.325

Experimental arm64 port for the Qualcomm SDA450 with PMI8950. It starts LineageOS 16.0 and 17.1 on a TB-X605F, with display, GPU, touch, Wi-Fi, Bluetooth, sound and cameras. The TB-X605L (4G) has its device tree in the same image, but nobody has tried it.

**[Technical documentation](docs/README.md)**: state of each part, hardware, USB, drivers, problems and causes, CVE list, build, revisions.

**[Download the last build](https://github.com/Dok-T/android_kernel_lenovo_X605F/releases/tag/latest-4.19)**: three TWRP zips. `Image.gz-dtb` alone is not a boot image. Read [how to install](docs/build.md#install) first and keep a backup.

## Build the TB-X605F target

Use a clean output directory and the dependencies listed in [the workflow](.github/workflows/kernel-x605f-4.19.yml). Run from the repository root in Bash.

```bash
set -euo pipefail
export ARCH=arm64 SUBARCH=arm64 LLVM=1
export CROSS_COMPILE=aarch64-linux-gnu- CROSS_COMPILE_ARM32=arm-linux-gnueabi-
mkdir -p out
make O=out vendor/x605f_defconfig
scripts/kconfig/merge_config.sh -m -O out out/.config arch/arm64/configs/vendor/x605f-peripherals.config
make O=out olddefconfig
make O=out -j"$(nproc)" Image.gz-dtb modules
boot=out/arch/arm64/boot
dts="$boot/dts/vendor/qcom"
cat "$boot/Image.gz" "$dts/sda450-x605f.dtb" "$dts/sdm450-x605l.dtb" | cmp - "$boot/Image.gz-dtb"
```

The standard image goes up to 1804.8 MHz (CPU) and 600 MHz (GPU). Two other zips only change the device tree. Their higher CPU clock has no real effect: see [clock variants](docs/build.md#clock-variants).

## Limits

- **Charge**: the hardware temperature limits stay on. Quick Charge was not measured on the tablet.
- **USB host**: fixed in r48, not tried on the tablet yet.
- **Encrypted Lenovo ROM**: access to its data was never tried on a tablet. Keep a backup.
- **Unmaintained parts**: the Qualcomm, Lenovo and Prima code gets no security fixes. See [security](docs/security.md).

The [platform](X605F-4.19-PORT.md) and [peripheral](X605F-4.19-PERIPHERALS.md) inventories preserve the initial comparison with Lenovo 3.18. They are history: most of their open items are done.

## Source and credits

The original Lenovo reference is on [official-3.18.120](https://github.com/Dok-T/android_kernel_lenovo_X605F/tree/official-3.18.120). The 4.19 donor is [fruzz3's Xiaomi Mi A2 Lite tree](https://github.com/fruzz3/android_kernel_xiaomi_msm8953/commit/7c160d0ca3fbb10676c26c9d99bb48f98eed8a30), based on [imren0x/msm-4.19](https://github.com/imren0x/msm-4.19/commit/e0c533e33f4b0875f7b4711b4a0e0a725a73be9c). Thanks also to [ximi-daisy](https://github.com/ximi-daisy/android_kernel_xiaomi_msm8953).

License: GPL-2.0-only
