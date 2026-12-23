# Lenovo Tab M10 Wi-Fi TB-X605F · Linux 4.19.325

Experimental arm64 port for the Qualcomm SDA450 with PMI8950. The GitHub Actions build produces a kernel with one appended device tree and a separate modules archive. **No boot or charging test on a tablet has been confirmed.** The kernel image alone is not a flashable Android boot image.

## Build the X605F target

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
dtb="$boot/dts/vendor/qcom/sda450-x605f.dtb"
cat "$boot/Image.gz" "$dtb" | cmp - "$boot/Image.gz-dtb"
```

The standard image uses the SDA450 bin 6 table up to 1804.8 MHz and the 600 MHz GPU table. Two overclock device trees are in separate zips: `-overclock.zip` (CPU 2016 MHz, GPU 650 MHz), which the project owner reports running on one tablet with r33, and `-overclock-2208.zip` (CPU 2208 MHz, GPU 700 MHz), never tried on a tablet. The fuses give no voltage above 2016 MHz: `cpr4-apss-regulator` continues the line of the last two fused voltages, within the 1.065 V platform limit. The trees have the same bootloader IDs, so never append two of them.

## Port status

- The FT8201 BOE and INX panels use the Lenovo 12-bit backlight sequence. Touch reset follows the panel sequence once the touchscreen has probed. Automatic touchscreen and SAR firmware updates are suppressed on this board.
- Keep the PMIC JEITA hard limit enabled. The Lenovo 3.18 software charging policy is incomplete on 4.19. Battery identification, charging, thermal control and suspend require hardware validation.
- Validate Android 9 first-stage mounts, ION, display composition, audio, cameras and built-in Pronto Wi-Fi against matching userspace. A 3.18 Wi-Fi module cannot be reused.
- The external USB boost, pogo controls, Type-C behavior and BayHub BH201 microSD support still need board-specific work.

The [platform](X605F-4.19-PORT.md) and [peripheral](X605F-4.19-PERIPHERALS.md) inventories preserve the initial comparison with Lenovo 3.18. Some outstanding items there have since been implemented.

## Source and credits

The original Lenovo reference is on [official-3.18.120](https://github.com/Dok-T/android_kernel_lenovo_X605F/tree/official-3.18.120). The 4.19 donor is [fruzz3's Xiaomi Mi A2 Lite tree](https://github.com/fruzz3/android_kernel_xiaomi_msm8953/commit/7c160d0ca3fbb10676c26c9d99bb48f98eed8a30), based on [imren0x/msm-4.19](https://github.com/imren0x/msm-4.19/commit/e0c533e33f4b0875f7b4711b4a0e0a725a73be9c). Thanks also to [ximi-daisy](https://github.com/ximi-daisy/android_kernel_xiaomi_msm8953).

License: GPL-2.0-only
