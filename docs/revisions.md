# Revisions

The number is the one of the GitHub Actions run. Only the last one is in the [release](https://github.com/Dok-T/android_kernel_lenovo_X605F/releases/tag/latest-4.19); the others are rebuilt from their commit.

revision | commit | content | result
-------:|:-------|:--------|:------
r24 | `82cd685294` | version name, build cache | built
r28 | `db4b703743` | qseecom, encryption engine, RNDIS, IPA off | stops on the logo
r29 | `0dff33aae2` | `binderfs` off | passes the logo, black screen
r31 | `b9353826ef` | GPU with the microcode of the ROM | **Android starts**
r32 | `09636feb22` | Wi-Fi, Bluetooth, compressed audio, video controls of 3.18 | used in r33
r33 | `d1468579b4` | 500 ms awake after a sensor event | used
r34 | `5d329a8b5e` | false temperatures removed | used
r35 | `c13067b0d3` | 2208 MHz zip | built. Used later with r45 and r46: [no real gain](build.md#clock-variants)
r36 | `bcb0be7e47` | sensors in CPU-Z, LED effects, wake gesture | built
r37 | `8d8428895d` | video frame size, FM radio, blue LED, headset microphone | built
r38 | `41620d706f` | charge with the Lenovo limits | built
r39 | `cb62dd3a47` | 3 A in the overclock zips | starts; photos still green
r40 | `403b73d65c` | two KernelSU fixes | QEMU
r42 | `a8ff7f46ba` | green photos, USB-C chargers | **photos right**, 2000 mA accepted
r43 | `486c9d9d50` | five fixes of the audit | QEMU
r44 | `39c721ac55` | 160 CVE | QEMU
r45 | `9eb275fd32` | headphones, red LED levels, TB-X605L tree | **confirmed**: cameras, headphones, FM, red LED, Wi-Fi, Bluetooth, MTP
r46 | `86da6d70b2` | green and blue LED levels | QEMU
r47 | `3847773c5f` | front flash with the LED | installed; no light seen yet with the camera
r48 | `a13b41915e` | USB host, USB gadget, webcam, large CD images, USB Wi-Fi drivers, KSM | see below
r49 | number in the release | zips without the false CPU clocks: GPU 650 or 700 MHz and charge only | compiled

r41 was stopped and replaced by r42.

## r48 in detail

commit | change
------:|:------
`e44cb08fcb` | the charger no longer takes the VBUS of the host port for a charger: [usb.md](usb.md#host-otg-no-charge-from-our-own-vbus)
`7886837c57` | removing a second gadget keeps MTP and ADB
`da0f3cc524` | webcam: 2 controls instead of 20
`1785f57c54` | emulated CD over 2.3 GB
`292e046122` | USB Wi-Fi drivers built in, interfaces `wlanusb0`…
`a13b41915e` | 24 families of USB Wi-Fi drivers, more network adapters and controllers, KSM; `IKHEADERS` removed

Tested in QEMU: gadget, webcam controls, CD image, page merge. The USB host fix needs the tablet.
