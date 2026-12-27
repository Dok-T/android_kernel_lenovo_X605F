# Problems met with this port

Each entry gives the line of the log or the code that proves the cause. Most of them have the same origin: the libraries of the ROM were made by Lenovo for the 3.18 kernel, and 4.19 answers something slightly different.

## Start

### Logo, no `/dev/binder`

With `CONFIG_ANDROID_BINDERFS=y`, the driver no longer creates `/dev/binder`. The `init` of Android 9 and 10 does not mount `binderfs`: every service stops. Fixed in r29 (`0dff33aae2`), **confirmed**. The CI refuses the option.

### Black screen, `CP initialization failed to idle`

```text
kgsl-3d0: GPU PAGE FAULT: addr = FC30F000 … (write permission fault)
```

The driver keeps the read pointer of the ring in protected memory, and updates it with a command (`CP_WHERE_AM_I`) that only a patched microcode may run. The microcode of the ROM is not patched. The driver now looks for the mark of the patch, with the rule of the mainline driver, and otherwise lets the hardware write in normal memory, as 3.18 does. r31 (`b9353826ef`), **confirmed**.

### Crash at 3.8 s in the eMMC driver

`qcom_ice_host_init()` read registers that the driver of the encryption engine had never mapped. Reproduced and fixed in QEMU: `8f7f10c3c7`.

### Stop on the logo, KernelSU

- **Log**: 9,709 lines of `KernelSU: on_post_fs_data already done` in `console-ramoops-0`.
- **Cause**: Android starts `zygote` and `zygote_secondary` within 1 or 2 ms. `ksu_handle_execveat_ksud()` tested `first_zygote` without protection. When both pass together, the same task is queued twice for `init`. It then points to itself, and `init` loops for ever in `task_work_run()`. The kernel does not crash, so the tablet does not restart.
- **Fix**: an atomic exchange. r40 (`06cf62627a`).
- **Test in QEMU**, both zygotes forced to start together: r38 and r39 stop 3 times of 3, the fixed kernel never in 3.
- With an older kernel, turn the tablet off and on again. No erase is needed.

### `/data` busy at shutdown, KernelSU

`pkg_observer.c` watches `/data/system` and `/data/adb` and kept their paths open. `umount` answered `Device or resource busy`, and the journal of `/data` had to be replayed at the next start. The watch already holds the inode: the path is now released. r40 (`403b73d65c`). QEMU: refused 4 times of 4 before, clean at the first try after.

## Camera and video

### Green photos

- **Seen**: the colour of a 2592x1944 photo was written in 1296x486 instead of 2592x972. The quarter with colour contained the whole scene.
- **Not the cause**: the caches. `ION_IOC_CLEAN_INV_CACHES` did not invalidate them (fixed in r39, `3e9ae6777e`), and the photos stayed green.
- **Cause**: the Lenovo library reduces the colour in the image processor (CDS). With each picture, the kernel must say whether it is reduced. In 3.18 this is in `v4l2_buffer.reserved`. In 4.19, `videobuf2-v4l2.c` always returns 0 there, and the driver put the value in `timecode.type`, which the library does not read.
- **Fix**: `camera_v4l2_dqbuf()` copies the format to `reserved`. r42 (`52e8fe028e`), **confirmed**, both cameras, CDS on and off.

### Black video with sound

`gralloc` reserves the picture with the formula of 3.18: 3,399,680 bytes for 1080x1920. The 4.19 driver asked for 3,432,448 with UBWC, and `videobuf2` refused each picture (`Failed to qbuf, -22`). The formula of 3.18 is back; 367,360 sizes compared, all the same for the four formats in use. r37 (`abff1f4d0e`), **confirmed**.

### scrcpy and other encoders

The control numbers of the Venus driver differ between 3.18 and 4.19. The ones of 3.18 are used: `09636feb22`, **confirmed**.

## Sound

### Headphones silent

The SGM3712 switch chooses the output with GPIO 92. The Qualcomm reference tree gives GPIO 91, 92 and 96 to an I2S link and to an amplifier that this tablet does not have. `gpio_request()` does not take the pin back, so the sound card wrote in vain. Both nodes are off: r45 (`599fec3159`), **confirmed**. A check of the compiled tree, one user for each GPIO, would have found it at once.

### FM radio silent

`can't get capture BE for Internal FM Capture`. In the device tree, the list of audio ports had 30 entries for 22 names. Eight ports without a name shifted all the next ones: FM, Bluetooth calls, loopback. `1110b67aca`, **confirmed**.

## Wi-Fi and Bluetooth

- **No `wlan0`**: `finit_module: Exec format error`. The Wi-Fi HAL loads a `wlan.ko` made for 3.18. The kernel now starts its built-in driver at that moment, and loads no code from the file. The capability and SELinux checks still apply. `5f277357df`, **confirmed**.
- **No Bluetooth**: the HAL makes tty calls on `smd_pkt`, which 4.19 refused. `5d7fae95bf`, **confirmed**.

## Charge

- **900 mA only** with a USB-A cable: 4.19 obeys the current that the Type-C plug announces. Lenovo uses the type of the charger. `41620d706f`.
- **100 mA** with a USB-C charger without BC 1.2: taken for a PC. `a8ff7f46ba`, **confirmed**, 2000 mA accepted.
- **False charge with an OTG adapter**: see [usb.md](usb.md#host-otg-no-charge-from-our-own-vbus).

## Speed and battery

Found by the audit of r42, fixed in r43, tested in QEMU:

defect | effect | commit
------:|:-------|:------
SELinux refused the kernel its own performance counters, because the policies of Android 9 and 10 do not know `perf_event` | the memory bus stayed at its highest vote as soon as a core was awake | `68ff1abc79`
Reading the clock was trapped | 14,000 ns or more for each read in QEMU, 190 ns or less after | `486c9d9d50`
`trace_printk()` in the audio driver | 11 MB of memory lost for eight cores | `2256d7e3af`
The right to send a signal was checked before the signal | a false refusal in the log every 10 s | `669053d222`
The old ION cache commands took any buffer | an application could make the kernel follow a wrong pointer | `5edc1cd4f7`

## Logs that look bad and are not

message | reason
:-------|:------
`scm_call failed 0x42000c16`, `hyp_assign_phys failed` | the chip refuses the same call with the Lenovo ROM
FT8201 errors `-107` | the panel is turning on, the driver tries again
`gfx3d_secure`, error `-14` | the second try succeeds
battery at -2.2 °C for four seconds at the start | before the first measure of the gauge. The charge starts after it

## Still open

- **Trails on the display.** Compared with 3.18 and not guilty: fences (the real code replayed on 174,000 pictures), backlight, panel commands, voltages. Three small differences stay: supplies kept on for the gestures, one discharge setting at power off, one DSI drive strength.
- **GPS**: no position at the last report.
- **eMMC command queue**: used by Lenovo, not here. The driver turns the encryption engine off in this mode: a risk for the data of an encrypted Lenovo ROM, so it is left off.
