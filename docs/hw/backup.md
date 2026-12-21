# Backup of EFS/IMEI and phone state (GT-I9000, CyanogenMod 7.2)

> **Done 2026-12-19**: see `backup-hashes.txt` and the "What actually happened" section at the end.

Why: the EFS partition (IMEI, radio calibration, `nv_data.bin`) is unique to the phone. Our flashing
(U-Boot into the KERNEL partition) does not touch it, but if something goes wrong the IMEI cannot be restored without a backup.
Everything below only **reads** the phone; nothing is flashed or erased.

## What the owner does (once)
1. Settings → About phone → tap "Build number" 7 times if "Developer options" is hidden
   (in CM 7.2 it is usually visible: Settings → Applications → Development).
2. Enable **USB debugging**.
3. Settings → CyanogenMod → (Performance/Applications) → **Root access: "Apps and ADB"**
   (in CM 7.2 the item may be called "Root access"). The Superuser app must allow adb.
4. Connect the phone to the PC with a cable. The phone may show a prompt: allow it.
5. Tell the agent "connected".

## What the agent does (commands, read-only)
```powershell
adb devices
adb shell su -c "id"
adb shell su -c "mount" > docs/hw/logs/cm72-mount.txt
adb shell su -c "cat /proc/partitions" > docs/hw/logs/cm72-partitions.txt
adb shell su -c "cat /proc/mtd" > docs/hw/logs/cm72-mtd.txt
adb shell getprop > docs/hw/logs/cm72-getprop.txt
```
Then find in the `mount` output the device `/efs` is mounted from (on the i9000 usually
`/dev/block/stl3`) and take an image and an archive (to internal storage, no microSD needed):
```powershell
adb shell su -c "dd if=/dev/block/stl3 of=/sdcard/efs-stl3.img bs=4096"
adb shell su -c "tar czf /sdcard/efs-files.tgz /efs"
adb pull /sdcard/efs-stl3.img local/backup/
adb pull /sdcard/efs-files.tgz local/backup/
```
Additionally (also read-only): images of the bootloader/kernel partitions for restoring, from the table
in `/proc/mtd` or `/proc/partitions` (`boot`, `recovery`, with the CM7 MTD layout `mtdblock*`).

`sha256` hashes of all files → `docs/hw/backup-hashes.txt` (only hashes go into git). The images themselves go to
`local/backup/` (in `.gitignore`); the owner should also copy them somewhere else.

## What we do not do
- No `dd of=/dev/block/...` (writes), `heimdall flash`, `erase`: only by a separate decision.
- Do not touch IBL/PBL/SBL and do not flash SPL.

## What actually happened (2026-12-19)
- `adb shell` in CM 7.2 is root right away (uid=0); `su -c "..."` without nested quotes hangs and is not needed.
- **MTD** layout (galaxysmtd): `/efs` = yaffs2 on `mtdblock4` (12.8 MB). Raw reads of
  `mtdblock0/4` give an I/O error after a few KB, `nanddump /dev/mtd/mtd4` reads the wrong size
  (stopped at 2 GB), so **raw images cannot be taken; the backup is file-level** (`tar /efs`, `/radio`),
  which is enough to restore the IMEI (`nv_data.bin`, `.nv_data.bak`).
- Logs: `docs/hw/logs/cm72-system.txt`, `cm72-getprop.txt`.
