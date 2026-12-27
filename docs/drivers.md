# Drivers and options

Configuration: `arch/arm64/configs/vendor/x605f_defconfig`, then `vendor/x605f-peripherals.config` (camera, audio, sensors). Everything is built in: the CI refuses a kernel with a loadable module, because the ROM has no matching module folder. The final configuration is `kernel.config` in each release.

## USB Wi-Fi adapters (r48)

`mac80211` with mesh, and these drivers: `ath9k_htc`, `carl9170`, `ath6kl_usb`, `ar5523`, `at76c50x`, `brcmfmac` (USB), `p54usb`, `libertas`, `libertas_tf`, `mwifiex_usb`, `mt7601u`, `mt76x0u`, `mt76x2u`, `rt2500usb`, `rt73usb`, `rt2800usb`, `rtl8187`, `rtl8192cu`, `rtl8xxxu`, `rsi_usb`, `zd1211rw`, `rndis_wlan`, `r8188eu`, `r8712u`. The ROM page lists [chips and firmware files](https://github.com/Dok-T/android_device_lenovo_X605F/blob/lineage-16.0/docs/usb-network.md).

What had to change to build them in (`292e046122`):

- `timer_delete_sync()` does not exist in 4.19: `del_timer_sync()`.
- `brcmfmac`: its Makefile did not find the headers when the output folder is another one.
- `r8188eu`: `Kconfig` only allowed a module, and `efuse_power_switch()` had the same name as in `rtlwifi`.
- The interfaces are named `wlanusb%d`. Android expects the internal chip on `wlan0`, and an adapter present at boot could take this name.

Realtek AC and AX chips (RTL8812AU, RTL8821CU and later) have no driver in Linux 4.19.

## USB network adapters

- Ethernet: `r8152`, `rtl8150`, `ax8817x`/`ax88179`, `smsc75xx`, `smsc95xx`, `lan78xx`, `dm9601`, `ch9200`, `sr9700`, `sr9800`, `mcs7830`, `cdc_eem`, `cdc_ncm`, and since r48 `catc`, `kaweth`, `int51x1`.
- PC links: `plusb`, `gl620a`, `ali_m5632`, `an2720`, `epson2888`, `kc2190`.
- Phones and modems: `rndis_host`, `cdc_mbim`, `qmi_wwan`, `huawei_cdc_ncm`, `cx82310_eth`, `kalmia`, `hso`, `vl600`, `option`, `sierra`.
- Serial: `ch341`, `cp210x`, `ftdi_sio`, `pl2303`.

## Controllers, keyboards, mice and tablets

- Controllers by USB and Bluetooth: Xbox (`xpad` with vibration), PlayStation (`hid-sony`, `hid-playstation`), Nintendo, Wii, Steam, and the common models with vibration.
- Flight and racing: `iforce`, `pxrc`, Thrustmaster, Saitek, Logitech.
- Keyboards and mice with their own protocol: Corsair, Roccat, SteelSeries, Holtek, Redragon, Logitech HID++, Lenovo, Apple and others.
- Graphics tablets: Wacom, UC-Logic, Waltop, Aiptek, Hanwang, KB Gear, Acecad, Pegasus.

The lights of a keyboard are driven by the keyboard itself: it only needs a port that gives power.

## Discs

`BLK_DEV_SR`, `CHR_DEV_SG`, `ISO9660_FS` with Joliet and compressed files, `UDF_FS`, `CDROM_PKTCDVD`. The ROM patches `vold` to use them. Reading a data disc as music, which had crashed a 4.9 kernel of another project, was tried in QEMU: the kernel refuses it without a crash.

## File systems and storage

- Disks and cards: ext4, F2FS with compression, exFAT, FAT, NTFS, HFS, HFS+, APFS, Btrfs, XFS, JFS, ReiserFS, NILFS2, UFS, Minix, EROFS, SquashFS. A driver in the kernel does not mean that Android mounts the disk by itself.
- Network: NFS 2, 3, 4.0, 4.1 and 4.2, SMB up to 3.1.1.
- `USB_UAS` for fast disks.
- I/O schedulers: `deadline` by default, `bfq`, `noop`.

## Memory, processor and network

subject | choice
-------:|:------
Compression of memory | ZRAM with LZ4, write-back possible
KSM | built in r48, off until the ROM writes 1 in `/sys/kernel/mm/ksm/run`
Processor governor | `schedutil`. `performance` and `powersave` are there too
Memory bus | `bw_hwmon` and `memlat`, on hardware counters
TCP | BBR by default, `cubic`, `bic`, `westwood`, `htcp`
Queues | `fq_codel` by default, `cake`, `fq`
VPN and filters | WireGuard, `ipset`
Link | ThinLTO

`IKHEADERS` was removed in r48: 3.4 MiB of headers inside the kernel, only for BPF tools, to make room.

## Must stay as they are

option | why
------:|:---
`ANDROID_BINDERFS` off | Android 9 and 10 need `/dev/binder`. With it, the start stops on the logo
`PRONTO_WLAN=y` | internal Wi-Fi. The HAL loads `wlan.ko`, and the kernel starts its built-in driver in place of the file
`NETFILTER_XT_MATCH_QTAGUID` | Android 9 counts the traffic of each application with it
`USB_CONFIGFS` | the only way to have ADB and MTP
`THERMAL_HWMON` off | CPU-Z and similar applications read `/sys/class/hwmon` first and then ignore the other sensors
`MMC_BLOCK_RPMB_BLKDEV` | the secure service of the Lenovo ROM wants a block device

## KernelSU Next

v3.4.2-legacy, manual hooks, no kprobes (`2bdfa5b979`). Hooks: `do_execveat_common()`, `vfs_statx()`, `newfstat`, `fstat64`, `ksys_read()`, `do_faccessat()`, `reboot`, `slow_avc_audit()`, `input_handle_event()`, `check_nnp_nosuid()`. `path_umount()` is backported in `fs/namespace.c`.

Two fixes on top, both [explained here](fixes.md#stop-on-the-logo-kernelsu): `06cf62627a` and `403b73d65c`.
