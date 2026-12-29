# forbidden-fruit: iOS 6.1.3 on the Samsung Galaxy S (GT-I9000)

A research port: the XNU kernel and the 32-bit iPhone 4 userland (iOS 6.1.3, 10B329) running natively on a 2010
Samsung Galaxy S (Samsung S5PV210 "Hummingbird", Cortex-A8). No emulation: our kernel patches, drivers and booter bring
up the hardware, and the iOS system files run on top, as Apple shipped them apart from the disk table, a few settings
and the disabled Setup Assistant. A few programs of iOS are changed in memory only, while they are loaded.

Inspired by [xnu-hd2](https://github.com/Garysss123/xnu-hd2) (iOS 7 on the HTC HD2), whose kernel tree is the base, and by
[iOS on iPod nano](https://github.com/nfzerox/iOSOniPodNano).

> **There is no ready image here, and there will not be one.** The repository holds only our own patches, code, scripts and
> notes. Apple's files and the PowerVR driver sources are not included; see [What is not included](#what-is-not-included).

## Status (2026-12-26)

The phone boots from a microSD card to the lock screen in about 25 seconds, reacts to touch and buttons, draws its UI with
the GPU, joins Wi-Fi, takes photographs, plays sound through the speaker, wired or Bluetooth headphones and records with the
microphone. With a SIM card it enters the mobile network, but there are no calls yet. It is an experiment, not something for
daily use.

| Part | State |
| --- | --- |
| Boot: U-Boot → our booter → XNU, root on microSD | works |
| Processor at 1 GHz (`galaxys_cpu=1000`, otherwise 800 MHz) | works; not tried for longer than a few minutes yet |
| Display 480×800 | works |
| Touchscreen (MXT224) | works |
| Brightness (S6E63M0 panel) | works; how true the dark levels look is not confirmed yet |
| Vibration | works |
| Buttons: Home, Power, volume | works |
| GPU (SGX540): system UI through our own GL plugin | works |
| Battery gauge and charging (MAX17040, MAX8998) | works |
| Power off | works |
| Sound (WM8994 codec, I2S, DMA) | works |
| Accelerometer (BMA023), so that the picture turns with the phone | works |
| Microphone | the main one works; the one of a headset is not used |
| OpenGL ES in applications | 2.0 works in Apple's Maps, other applications are not tried; 1.1 has only run in our own test on the phone |
| Wi-Fi (BCM4329, our own driver) | works |
| Light sensor (GP2AP002) | works |
| Compass (YAS529) | works after calibration; sometimes the arrow stops or iOS reports interference until it is calibrated again |
| Proximity sensor (GP2AP002) | iOS switches it on and gets near and far; its real use comes with phone calls |
| USB (usbmux) | Windows takes the phone for an iPhone and the kernel's log can be read over the cable; iTunes shows the phone and its summary, synchronising and backups are not tried; no pictures (PTP) |
| Sleep | the processor goes without power and iOS wakes up with Home, Power or the cable (`galaxys_sleep=3`); the modem stays in its network meanwhile; that a call wakes the phone is not tried, how long the battery lasts is not measured |
| Bluetooth (the other half of the BCM4329) | headphones pair, connect by themselves and play music, their volume buttons work, pause from them does not hold; calls and Voice Memos have no sound there |
| Cellular modem (XMM6180) | iOS takes the PIN of the SIM card, stays in the network, shows its name and strength; codes such as `*100#` work; calls, messages and data are not there yet |
| Activation | works |
| Cameras | the one at the back: preview, focus and photographs of 2560x1920; no video or front camera yet |

The card is made by [tools/cardmaker](tools/cardmaker/) from an IPSW under Windows, with the whole card for the data; it can also enlarge the data partition of a card that is in use ([docs/build.md](docs/build.md)). Enlarging has been used on a real card, installing only on image files.

Setup Assistant is skipped in the SD image. lockdownd is made to report the device as activated (D-090); this is not an Apple activation, and there is no App Store.

## How it works

1. **U-Boot** (our cut-down build of U-Boot aries, in the KERNEL partition) loads `galaxys/booter.bin` from the card. It is
   the only thing written to the phone's internal storage.
2. **The booter** ([booter/](booter/), on top of GenericBooter) lays out the kernel, the device tree and the boot arguments.
3. **XNU** (xnu-hd2 at a pinned commit + [patches/xnu/](patches/xnu/)) has the S5PV210 platform code and the drivers.
4. **iOS 6.1.3** starts from the card's HFS+ partitions.
5. **The GL plugin** ([userland/gleng/](userland/gleng/)) takes the place of Apple's GPU driver, in backboardd and in
   applications.

The same iOS image also runs in QEMU (`realview-pb-a8`). Everything that does not need the real hardware is tested there first.

## Where to read

| Path | What it is |
| --- | --- |
| [docs/build.md](docs/build.md) | building the toolchain, the kernel, the QEMU lab, the SD image and the booter |
| [docs/PLAN.md](docs/PLAN.md) | milestones, hardware map, boot contract, what is next |
| [docs/DECISIONS.md](docs/DECISIONS.md) | why things are the way they are (D-001 …) |
| [docs/JOURNAL.md](docs/JOURNAL.md) | what was done day by day, with failures |
| [docs/hw/](docs/hw/) | the phone: backup, U-Boot, GPU notes, logs of the runs on the phone |
| [docs/logs/](docs/logs/) | logs of the QEMU runs |
| [patches/](patches/) | patches to XNU (by subject), to the rest of the xnu-hd2 tree and to the GPU services |
| [docs/patch-notes.md](docs/patch-notes.md) | what each kernel change is for |
| [docs/boot-args.md](docs/boot-args.md) | all boot arguments of the kernel |
| [tools/](tools/) | build scripts, log decoder, host tests |
| [references/linux-s5pv210/](references/linux-s5pv210/) | device tree sources of the Galaxy S from mainline Linux |
| [AGENTS.md](AGENTS.md) | working rules; much of the code was written with an AI agent |

## What is not included

- **Apple:** firmware (IPSW), system files, kernelcache, device trees, decryption keys. You need your own copy of the
  iPhone 4 firmware.
- **Imagination Technologies / Samsung:** the PowerVR SGX driver sources and microkernel. Without them the kernel still
  builds, and the UI is drawn by the CPU.
- **Samsung / Broadcom:** the firmware of the modem, of Wi-Fi and of Bluetooth, and the settings of the modem, which hold the IMEI. You need
  your own copies of these too.
- **xnu-hd2:** clone it yourself, see [docs/build.md](docs/build.md).

All of these belong in `local/` or `references/xnu-hd2/`, which git ignores. Please do not add them in issues or pull requests.

## Before you try this on a phone

Flashing can destroy a phone. Back up EFS (it holds the IMEI) first: [docs/hw/backup.md](docs/hw/backup.md). Write only the
KERNEL partition and never the bootloaders: [docs/hw/uboot.md](docs/hw/uboot.md). It was tried on one GT-I9000 with
CyanogenMod 7.2; other models of the Galaxy S family are different. You do this at your own risk.

## Licence

Our own code, scripts and notes are under the [MIT licence](LICENSE). It does not cover what belongs to others:

- Patches follow the licence of the code they change: Apple Public Source License 2.0 for XNU, GPL for U-Boot (`tools/uboot/patches/`)
  and xpwn (`tools/docker/xpwn-readlink.patch`), and the terms of the PowerVR DDK for `patches/sgx/`.
- Files that `patches/xnu/` adds as new are ours, with two exceptions. `pexpert/arm/pe_s5pv210_galaxys.c` is based on `pe_s5l8930x.c` from the
  same tree and stays under that file's terms. The files in `sgx/` replace the operating system layer of the PowerVR DDK and follow
  its structure; treat them as covered by its terms.
- Files the xnu-hd2 author added to XNU carry no licence of their own ("provided for inspection", see its `LICENSE-NOTICE.md`). Lines of
  them quoted in our patches stay under those terms.
- The files in `references/linux-s5pv210/` are GPL-2.0, from Linux.

This project is not affiliated with Apple, Samsung or Imagination Technologies. iOS and iPhone are trademarks of their owners.
