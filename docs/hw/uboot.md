# U-Boot aries and the booter on the phone: instructions for the owner (M0.5.5, M4)

Status: **runs on the phone** since 2026-12-19 (U-Boot v5). Decisions: D-011, D-012. The files under `local/` are built with
`tools/build-uboot.sh` and `tools/build-booter-sdcard.sh`; they are not in git.

## What is flashed and where

| File | Where | Hash (sha256) |
|---|---|---|
| `local/flash/u-boot.bin` (429 584 bytes, v5) | partition **KERNEL** (the one CM7 puts `boot.img` into) | `146b65a938ba24e69a26c36ecee216da3d14922995966f6a14440e13f4b204b6` (v5, booter at 0x30800000, D-012) |
| `local/flash/sdcard/galaxys/booter.bin` | a **file** on microSD (FAT32), not flashed | see `local/flash/SHA256SUMS` |
| `local/flash/cm7-boot.img` | back to CM7: into KERNEL again | `8fd5c310d4b587a6f8e823c78cc29adac7cb40e330c6a06f38d4c9ef45bbdd4d` |

For the first start use the **dry-run** booter: it does all the preparation (kernel, DeviceTree, boot_args),
prints everything to the screen and the RAM log and **stops before jumping into the kernel**. The real one
(`local/flash/booter-full.bin`) replaces it after a successful dry run.

## Why our U-Boot build is safer than the stock aries one

The stock U-Boot aries expects its own UBI layout: its default menu item (Fastboot,
after 20 s) runs `ubi part ubi` over `0x2380000–0x1EB00000`, where CM7 keeps
system/cache/datadata/**EFS**/radio; it stores env in OneNAND (`saveenv` at `0x1940000`) and has
"Update u-boot" / "Update SPL" items. Ours (`tools/uboot/`, `tools/build-uboot.sh`):
- env only in RAM (`ENV_IS_NOWHERE`), no OneNAND/UBI/mtdparts/fastboot/DFU/thor commands at all;
- a 5-item menu, none of which writes to internal storage:
  1. **XNU boot**: `galaxys/booter.bin` from microSD → `0x30800000`, `go` (D-012);
  2. **XNU probe**: dumps of the display/clock/timer/VIC registers to `galaxys/*.bin` on microSD;
  3. **Dump RAM log**: `0x34F00000` (1 MiB) → `galaxys/xnulog.bin`;
  4. **microSD — USB Mass Storage**: the card shows up on the PC as a USB drive;
  5. **Reboot**.
- the build checks that the dangerous options and stock menu strings are absent from the image.

U-Boot writes only to microSD (FAT), and only in items 2–3.

## ⚠ Before flashing

- Flash **only KERNEL**. Never touch SPL/PBL/SBL (`--PRIMARY_BOOT`, `--SECONDARY_BOOT`,
  `--IBL+PBL`, `--SBL`), `--EFS`, `--PARAM`, do not tick re-partition, do not flash a PIT.
- The EFS backup is already taken (`docs/hw/backup.md`): make sure a copy lives off the phone.
- While U-Boot is installed, CM7 will not boot and recovery will not open from the buttons (U-Boot has its own
  combination). Download mode (Vol− + Home + Power) stays: it lives in SBL, U-Boot does not touch it.
- Battery charged > 50 %, do not pull the cable during flashing.

## Steps

1. Format a microSD (up to 32 GB) as FAT32, create a `galaxys` directory, copy
   `local/flash/sdcard/galaxys/booter.bin` there. Insert the card into the phone.
2. Power the phone off, enter Download mode: **Vol− + Home + Power**, connect USB.
3. Check the connection (writes nothing):
   ```powershell
   heimdall detect
   ```
4. **This writes to the phone's internal storage (the KERNEL partition).**
   ```powershell
   heimdall flash --KERNEL local\flash\u-boot.bin --no-reboot
   ```
   Wait for "Upload successful", then reboot the phone with a long Power press (or pull the battery for 2 s).
5. U-Boot menu: **Power + Home** at power-on (on the Galaxy S). Volume moves, Power selects
   (if not, take a photo of the screen and we will sort it out). Without buttons U-Boot falls through to distro boot
   from microSD (a card without `extlinux.conf`: nothing happens, it stays in the console).
6. Item **XNU probe** → then **microSD — USB Mass Storage** → on the PC take from `galaxys/`
   the files `fimd.bin clock.bin pwm.bin vic0.bin` → put them in `docs/hw/logs/`.
7. Item **XNU boot** (dry run): the screen shows the booter's text and coloured bars at the bottom:
   blue (booter started) → green (kernel laid out) → yellow (DeviceTree and boot_args) →
   purple (dry run, stop). Red: booter panic. Take a photo of the screen.
8. Reboot (long Power) → menu → **Dump RAM log** → USB Mass Storage → take
   `galaxys/xnulog.bin` (checks whether RAM survives a reboot; starts with `GSLG`).

If the screen is black after "XNU boot", the booter did not recognise the display state and left it alone
(the text is in the RAM log anyway, step 8).

## Menu buttons (2026-12-19)

In U-Boot v1–v3 the buttons did not work: auto-detection picked the "aries" board without gpio-keys. Since v4
(patch 0003, forced galaxys) the buttons work: volume moves, Power selects.

### Auto-save (since v2)

On the owner's phone the menu did not react to buttons; on timeout (20 s) the first item
"XNU boot" runs. So since v2 that item itself, before starting the booter: shows `coninfo` (the list of input
devices, 5 s, can be photographed), saves **to the card root** the previous RAM log `galaxys-xnulog-prev.bin`
(if it survived the reset), the dumps `galaxys-{fimd,clock,pwm}.bin` (VIC and GPIO are read by the booter: U-Boot crashes reading VIC0)
(fatwrite in U-Boot 2018.09 cannot write into subdirectories), and prints the selected board DT.
Everything is written only to microSD. Read the card on the PC (card reader); USB Mass Storage is unreachable
without buttons.

## Back to CM7

Download mode → **write to KERNEL**:
```powershell
heimdall flash --KERNEL local\flash\cm7-boot.img
```
CM7 data is not affected (U-Boot never touched it).

## microSD with iOS 6 (M6, D-014)

> Simpler, and with the whole card for the data: `tools/cardmaker/cardmaker.py`, see [build.md](../build.md) (D-099). What follows is the way with a ready image.

Image: `local\flash\sdcard-ios6\galaxys-sd-ios6.img` (2.28 GB; hashes in `SHA256SUMS` next to it).
Partitions: 1: FAT32 `GALAXYS` (`galaxys\booter.bin`: root on the card, `galaxys\booter-ramdisk.bin`:
the old Darwin boot from a ramdisk), 2: HFS+ iOS root, 3: HFS+ `/private/var`.

> ⚠ Writing the image **erases the whole microSD**. Copy the files you need off the card first.
> In the imaging tool, check that the card reader with the microSD (≈32 GB) is selected and not another disk.
> Nothing is written to the phone's internal storage; U-Boot in the KERNEL partition stays as it is.

1. Write the image to the card: balenaEtcher (Flash from file) or Rufus (DD image mode).
2. Windows shows only the `GALAXYS` drive; **decline** any offer to format the other partitions.
3. Card into the phone → U-Boot menu → **XNU boot**. Screen: lines `[galaxys-sd]`, `BSD root: disk0s2`,
   mounting `/` and `/private/var`, then iOS services start (iOS has no `login:` prompt).
4. After 3–5 minutes: hold Power → U-Boot → **Dump RAM log** → send `galaxys-xnulog.bin` and a photo of the screen.

To go back to booting from the ramdisk: on the `GALAXYS` drive rename `galaxys\booter.bin` → `booter-sdroot.bin`,
`galaxys\booter-ramdisk.bin` → `booter.bin`.
