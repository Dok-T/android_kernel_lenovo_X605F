# Hardware

The values come from the Lenovo 3.18 source (branch [`official-3.18.120`](https://github.com/Dok-T/android_kernel_lenovo_X605F/tree/official-3.18.120)), from the Lenovo boot image, or from logs of the tablet. The files are in `arch/arm64/boot/dts/vendor/qcom/`.

file | content
----:|:-------
`sda450-x605f.dts`, `sdm450-x605l.dts` | the two models
`x605f-lenovo.dtsi` | board: memory, display, touch, battery, charger, LED, SD card
`x605f-peripherals.dtsi`, `x605f-camera.dtsi` | USB, audio, sensors, cameras
`x605l-lenovo.dtsi` | mobile data of the 4G model
`x605f-overclock.dtsi`, `x605f-overclock-gpu700.dtsi`, `x605f-fast-charge.dtsi` | variants
`x605f-batterydata-*.dtsi` | the two Lenovo batteries

## Models and device trees

The bootloader (LK) chooses the tree from these identifiers:

model | `qcom,msm-id` | `qcom,board-id` | `qcom,pmic-id`
-----:|:--------------|:----------------|:-------------
TB-X605F | 351 (SDA450) | 8 0 | 0x10016 0x10011 0 0
TB-X605L | 338 (SDM450) | 8 0 | 0x10016 0x10011 0 0

Both trees are at the end of `Image.gz-dtb`. As in the Lenovo image, only six lines differ: model, compatible, msm-id, msm-name and the two states of the IPA. `.github/scripts/check-dtbs.sh` checks this. Never put two clock variants of the same model in an image: LK could take either.

## GPIOs

GPIO | use
----:|:---
12 | USB host: external boost that feeds VBUS
13 | USB host: Type-C charge path, active low
16 | backlight enable
20 | USB host: Lenovo OTG flag
36, 91 | the two speaker amplifiers
45 | USB host: supply of the pogo connector
64, 65 | touch: reset, interrupt
85 | volume up
92 | SGM3712 switch: 0 speakers, 1 headphones
96 | SGM3712 switch: enable
131 | Wi-Fi SAR sensor
141 | power of the microSD bridge

All the pins of the compiled tree were compared with the ones of Lenovo for this tablet: no wrong setting was found for a part that is present.

**Trap.** `gpio_request()` does not change the function of a pin with this pin controller. When another node has already put the pin in an I2S function, the driver writes to it without any effect. This is what made the headphones silent, see [fixes.md](fixes.md#headphones-silent).

**Do not read** `/sys/kernel/debug/gpio` or `/sys/kernel/debug/pinctrl`: the tablet restarted during that read, without a panic. Probable cause, not proven: the read touches pins that the secure hardware keeps for itself.

## LED

colour | circuit | control
------:|:--------|:-------
red | charger PMI8950 | on or off in hardware. The driver switches it 200 times per second for 254 levels. Steady at full light in suspend
green | MPP2 of the PMI8950 | sinks 20 mA while the line `DTEST2` is high; a PWM of the PMIC drives this line: 63 levels, 512 Hz, also in suspend
blue | MPP2 of the PM8953 | same as green

`/sys/class/leds/{red,green,blue}/brightness` takes 0 to 255. The file `dim_levels` tells the ROM that each value gives its own light.

`leds-x605f-flash` gives the front camera a flash and a torch made of the three colours. The light before the photo is at a quarter; the torch goes to full after 2.5 s. The camera only uses it when `camera_config.xml` names it. There is no flash LED on the tablet: the flash nodes of the PMI8950 in the Lenovo tree lead nowhere.

## Display and touch

- Panel 1200x1920, video mode, FocalTech FT8201 (BOE or INX). The backlight is set by DCS commands with the Lenovo 12-bit sequence, not by the WLED driver.
- The touch and the panel are the same chip: the touch reset follows the panel sequence, and the driver sleeps before the panel loses its supply.
- 10 fingers. The kernel never writes the firmware of the touch chip.
- Gestures with the screen off: `/sys/bus/i2c/devices/3-0038/fts_gesture_mode`. The panel supplies stay on in this mode.
- Colours: `/sys/devices/platform/kcal_ctrl.0/` (`kcal`, `kcal_sat`, `kcal_val`, `kcal_cont`).

## Charge

limit | standard zip, as Lenovo | overclock zips
-----:|:------------------------|:--------------
battery | 2400 mA, 4.4 V, stops at 100 mA | 3000 mA, same voltage
5 V charger | 2000 mA | up to 3000 mA when the USB-C charger announces it
Quick Charge 2.0, 3.0 | 1500, 2500 mA | 1800, 3000 mA
PC, charging port (CDP) | 1500 mA | 1500 mA
below 15 °C | 1400 mA | 1400 mA
above 45 °C | 2400 mA and 4.10 V | 2400 mA and 4.10 V
at 0 °C and above 50 °C | no charge | no charge

- The hardware limits of the charger (JEITA, 0 and 55 °C) stay on, under the software ones. The build checks them in each tree.
- No USB Power Delivery: the PM8953 only reads the current that a USB-C port announces. 5 V and 3 A is the most possible, whatever the charger.
- A USB-C charger that does not answer the USB 2.0 detection (BC 1.2) looked like a PC and got 100 mA. The Type-C current is used for it since r42: 2000 mA accepted on the tablet.
- **TB-X605L**: the Lenovo thermal service has rules that reduce the charge for this chip, through a file that this kernel does not have. Its charge may be hotter than with Lenovo. Not fixed: do not try it unattended.

## Sensors

One accelerometer, behind the audio processor (ADSP). No gyroscope, light sensor, or magnetic cover sensor. The Wi-Fi SAR sensor is an ABOV A96T316.

The events reach Android through QRTR. `CONFIG_QRTR_WAKEUP_MS=500` keeps the tablet awake long enough to read them, as `ipc_router` did in 3.18.

## Memory map

address | content
-------:|:-------
`0x80000000` | start of the memory; the kernel is loaded here, plus its text offset
`0x83300000` | crash log (`ramoops`, 1 MiB), at a place that the TWRP kernel reserves too
`0x83400000` | device tree that LK writes
`0x84500000` | reserved area of the Lenovo tablet, 35 MiB

The kernel with its BSS must end below `0x83300000`, or it would be over the crash log. The build stops otherwise. r48 ends at `0x8323e000` in a local build: 776 KiB are left for new drivers.
