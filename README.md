# Linux 4.19 Kernel for Xiaomi Mi A2 Lite (daisy)

Linux 4.19 kernel (`daisy-4.19`) for Xiaomi Mi A2 Lite (`daisy` / MSM8953), targeting Android 17.
Based on [`imren0x/msm-4.19`](https://github.com/imren0x/msm-4.19) (`mi8953/latest`).

## Standalone Build

```bash
export ARCH=arm64
export SUBARCH=arm64
make O=out LLVM=1 vendor/msm8953-perf_defconfig vendor/mi8953.config vendor/daisy.config
make O=out LLVM=1 -j$(nproc) Image.gz-dtb
```

Output: `out/arch/arm64/boot/Image.gz-dtb`

## Credits
- [imren0x/msm-4.19](https://github.com/imren0x/msm-4.19)
- [ximi-daisy/android_kernel_xiaomi_msm8953](https://github.com/ximi-daisy/android_kernel_xiaomi_msm8953)

License: GPL-2.0-only
