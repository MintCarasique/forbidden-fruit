# iOS 6.1.3 userland in QEMU: daemons (M3)

Source: `docs/logs/m3-qemu-ios6.txt` (2026-12-19), xnu-hd2 ARMPBA8 kernel + patches 0001–0009,
boot-args `rd=disk0s1 ios7lab_sdroot=1 ios7lab_vmabi=1 galaxys_ios6=1 -v`, unmodified 10B329 rootfs.

"exec OK" means the kernel completed `posix_spawn`/exec (dyld + the shared cache worked). What happened to the
process afterwards (running / crashed / waiting for hardware) was not analysed in this run; see "Next".

| Process | Launch | Note |
| --- | --- | --- |
| `/sbin/launchd` | **running** | `*** launchd[1] has started up ***`, verbose → /dev/console |
| `/sbin/fsck_hfs` (×2) | running | disk0s1, disk0s2: QUICKCHECK, FILESYSTEM CLEAN |
| `/sbin/mount` | running | `/` ro, journaled; `/private/var` rw |
| `/Applications/kbd.app/kbd` | exec OK |  |
| `/System/Library/CoreServices/AppleIDAuthAgent` | exec OK |  |
| `/System/Library/CoreServices/DumpPanic` | exec OK |  |
| `/System/Library/CoreServices/MobileStorageMounter.app/MobileStorageMounter` | exec OK |  |
| `/System/Library/CoreServices/OTACrashCopier` | exec OK |  |
| `/System/Library/CoreServices/USBDeviceArbitrator.app/USBDeviceArbitrator` | exec OK |  |
| `/System/Library/CoreServices/powerd.bundle/powerd` | exec OK |  |
| `/System/Library/CoreServices/prdaily` | exec OK |  |
| `/System/Library/Frameworks/PassKit.framework/passd` | exec OK |  |
| `/System/Library/PrivateFrameworks/HomeSharing.framework/Support/itunescloudd` | exec OK |  |
| `/System/Library/PrivateFrameworks/IAP.framework/Support/iaptransportd` | exec OK |  |
| `/System/Library/PrivateFrameworks/IMCore.framework/imagent.app/imagent` | exec OK |  |
| `/System/Library/PrivateFrameworks/MediaRemote.framework/Support/mediaremoted` | exec OK |  |
| `/System/Library/PrivateFrameworks/MobileAccessoryUpdater.framework/Resources/fud` | exec OK |  |
| `/System/Library/PrivateFrameworks/MobileBackup.framework/backupd` | exec OK |  |
| `/System/Library/PrivateFrameworks/MobileSoftwareUpdate.framework/Versions/A/Resources/softwareupdated` | exec OK |  |
| `/System/Library/PrivateFrameworks/WirelessDiagnostics.framework/Support/awdd` | exec OK |  |
| `/bin/launchctl` | exec OK |  |
| `/sbin/mount_nfs` | exec error 2 | ENOENT: not in the rootfs, expected |
| `/usr/libexec/CrashHousekeeping` | exec OK |  |
| `/usr/libexec/UserEventAgent` | exec OK |  |
| `/usr/libexec/accessory_device_arbitrator` | exec OK |  |
| `/usr/libexec/atc` | exec OK |  |
| `/usr/libexec/atwakeup` | exec OK |  |
| `/usr/libexec/audio_device_arbitrator` | exec OK |  |
| `/usr/libexec/backboardd` | exec OK | last in the log; next comes GPU/display (M8) |
| `/usr/libexec/configd` | exec OK |  |
| `/usr/libexec/deleted` | exec OK |  |
| `/usr/libexec/fseventsd` | exec OK |  |
| `/usr/libexec/hpfd` | exec OK |  |
| `/usr/libexec/installd` | exec OK |  |
| `/usr/libexec/keybagd` | exec OK |  |
| `/usr/libexec/locationd` | exec OK |  |
| `/usr/libexec/lockdownd` | exec OK |  |
| `/usr/libexec/lskdd` | exec OK |  |
| `/usr/libexec/misd` | exec OK |  |
| `/usr/libexec/mtmergeprops` | exec OK |  |
| `/usr/libexec/ptp_device_arbitrator` | exec OK |  |
| `/usr/libexec/ptpd` | exec OK |  |
| `/usr/libexec/timed` | exec OK |  |
| `/usr/libexec/vendor_device_arbitrator` | exec OK |  |
| `/usr/libexec/wifiFirmwareLoader` | exec OK |  |
| `/usr/sbin/BTServer` | exec OK |  |
| `/usr/sbin/mDNSResponder` | exec OK |  |
| `/usr/sbin/mediaserverd` | exec OK |  |
| `/usr/sbin/syslogd` | exec OK | started, opens /dev/dtracehelper → ENOENT (normal) |
| `/usr/sbin/wifid` | exec OK |  |

## Long run (600 s): `docs/logs/m3-qemu-ios6-long.txt`
- 61 launches: additionally `notifyd`, `securityd`, `daily`, `mstreamd`, `profiled` and
  **`/System/Library/CoreServices/SpringBoard.app/SpringBoard` (exec OK)**.
- `powerd`: EXC_BAD_INSTRUCTION in the shared cache (pc `0x33f855d4`) → launchd restarts it.
  Suspicion: an instruction/coprocessor not supported by the lab kernel; to be analysed.
- `mediaserverd`: "Data/Stack execution not permitted … read-write" (JIT/execution from data).
- `mDNSResponder`, `imagent` restart (they crash; cause not analysed).
- Around minute 8: a **kernel panic**; the panic text did not reach the serial log (only "Waiting for
  remote debugger"). Next step: remove the `debug=0x16e` wait and print the panic string.

## Analysis (D-009) and a stable run: `docs/logs/m3-qemu-ios6-stable.txt`
- **The panic at minutes 8–13** is not a crash but a hang: `ReportCrash` calls
  `stack_snapshot` → `bkpt` → KDP; after the snapshot the return went to the same `bkpt`, and the second entry waited for
  the debugger. Fixed by patch 0010 (along the way a wrong `__abort_count`
  and a corrupted SVC `sp` on return from a kernel prefetch abort were found and fixed; the latter showed up as the
  stack protector firing in `stack_snapshot2`).
- After that: assert `pmap->pm_stats.wired_count >= 1` in `launchd` (a wired accounting bug
  in the xnu-hd2 pmap) → patch 0011 (clamp at zero).
- Result: ~17 minutes without a panic, 82 process launches, the stack snapshot works.
- **`powerd`** is not an emulation bug: `udf` (`__builtin_trap`) in `_CFBasicHashAddValue+0x28`,
  stack `CFDictionaryAddValue ← _addDefaultEnergySettings ← IOPMCopyPowerProfiles ←
  _copyActivePMPreferences` (IOKitUser). CF stops the process when adding to an
  immutable dictionary or a dictionary with a corrupted type; most likely the IOPM/IORegistry answer
  differs from an iPhone (no PMU/power driver). It crashes in a loop but does not bring the system down.
  Next step: see which IOPMrootDomain/battery properties `IOPMCopyPowerProfiles` reads.
- `mediaserverd`, `mDNSResponder`, `imagent` still restart, not analysed.

## Next
- A test service that calls `stack_snapshot` right after boot (checks 0010 in ~2 minutes).
- Long run: what `backboardd` does (expected to wait for IOMobileFramebuffer/IOSurface/GPU).
- Disable one by one the daemons waiting for missing hardware (baseband/CommCenter, BT, Wi-Fi):
  via `launchctl unload`/editing `/System/Library/LaunchDaemons` in the lab copy of the rootfs, recording it here.
