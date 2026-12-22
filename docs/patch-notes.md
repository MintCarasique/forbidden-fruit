# What each kernel change is for

Until 2026-12-22 the kernel changes were 117 patches in the order in which they were made. They are grouped by subject now
([patches/xnu/](../patches/xnu/)); the sources are the same, byte for byte. This file keeps the descriptions of the old
patches. Numbers such as "0098" in comments of the kernel code, in the journal and in the decisions are the numbers used here.
The old files are in the git history (commit `7e6d0a7`).

## 0001-build

### 0001 iokit: add missing Makefile for IOKit/storage headers

```text
The xnu-hd2 source export ships iokit/IOKit/storage/*.h and lists 'storage'
in iokit/IOKit/Makefile INSTINC_SUBDIRS, but has no Makefile in that
directory, so 'make exporthdrs' fails. Cloned from IOKit/nvram/Makefile.
```

### 0002 libkern: make HD2 publication notice valid C/yacc

```text
The xnu-hd2 export prepended a '# HTC HD2 integration/publication changes' line
to these files. In a C header template and yacc sources a leading '#' line is
an invalid preprocessing directive. Turn it into a C comment, text preserved.
```

### 0003 hd2: make cross-directory includes relative

```text
Five HD2 sources include headers that live in other directories by bare name,
relying on include roots of the original (unpublished) target configuration.
Adding those roots globally shadows kern/debug.h etc., so use relative paths.
```

### 0004 hd2: complete QSD8250_LEO source lists

```text
Several HD2 sources are in the public export but not in iokit/conf/files.arm,
so mach_kernel fails to link (ios7leo_register_display, leo_cow_*, ...).
leo_scanout_row.c is not published at all; add a clean reimplementation.
Five diagnostic observers used by IOS7LeoSDLogger are unpublished too;
add explicit no-op build stubs (leo_unpublished_stubs.c).
```

### 0105 galaxys: -O2 for osfmk too

```text
osfmk/conf/Makefile.arm sets its own CFLAGS_RELEASEARM, so patch 0101 (-O2 for RELEASE) changed everything but osfmk: the
scheduler, page faults, pmap, IPC, the copy routines and the locks stayed at -O0. RELEASE is -O2 there now, and the
-O0 of single files (vm_fault, vm_pageout, sched_prim, thread_call, rtclock, device_server) is only for other configurations.
```

## 0002-arm-kernel-fixes

### 0010 arm: resume after a kernel bkpt handled by KDP (fixes stack_snapshot hang)

```text
stack_snapshot2() enters KDP with "bkpt #0". The prefetch-abort handler returned to the
same bkpt, so the next pass entered KDP without a pending stackshot and waited for a remote
debugger: any iOS process calling stack_snapshot (ReportCrash, watchdogs) froze the system.
Also return from kernel prefetch aborts via return_to_kernel (SVC sp/lr were not restored).
```

### 0011 arm/pmap: saturate wired_count instead of asserting/panicking

```text
The WIRED flag is a per-physical-page attribute but wired_count is per pmap, so the
counter can be debited for wiring that pmap never credited (seen as
"Assertion failed: pmap->pm_stats.wired_count >= 1" in launchd after ~13 min of iOS 6).
The counter is statistics only; clamp at zero and warn once. A real fix needs per-mapping
wired state (a software PTE bit) — see DECISIONS.
```

### 0014 galaxys: ISB after CSSELR/CPACR writes on real Cortex-A8

```text
ARMv7 requires an ISB between writing CSSELR and reading CCSIDR, and after enabling
cp10/cp11 in CPACR before the first VFP instruction. Leo had them; QEMU tolerates
their absence on ARMPBA8, real S5PV210 hardware may not.
```

### 0017 galaxys: user alignment faults and Debugger bkpt in fatal path

```text
User-mode alignment faults raise EXC_BAD_ACCESS (EXC_ARM_DA_ALIGN) instead of a kernel panic;
the Debugger() bkpt during a fatal abort is stepped over (no recursive-abort loop). Phone only.
Applies after 0007, 0010 and 0016 (same file).
```

### 0019 galaxys: restart BSD syscalls on ERESTART instead of panicking

```text
unix_syscall and unix_syscall_return panicked on ERESTART ("restarting syscall"),
seen in mediaserverd on the phone. Step pc back over svc so the call is re-issued. Phone only.
```

### 0035 galaxys: clear FPEXC at boot, keep VFP off for threads without live state (D-021)

```text
Lazy VFP switching saves registers only for a thread marked vfp_enable and relies on the
undefined-instruction trap to load them. With FPEXC.EN left set by the boot chain no thread
ever traps, none is marked, nothing is saved: all user threads share d0-d31. On the phone
launchd zeroes its fd_set with q4 kept across select() and got another thread's data in it
(select returned 2-4 for one fd, the kqueue thread spun logging, the log queue overflowed and
launchd died). Clear FPEXC in init_vfp, turn VFP off on every switch away from a thread
without live VFP state, and load+mark atomically in the trap.
```

### 0068 galaxys: thread timers: read/write the accumulator, not tstamp

```text
osfmk/arm/etimer.c timer_grab() returned *(uint64_t *)timer and timer_update() wrote it, but the first
64 bits of struct timer are tstamp (time the timer was last started), not low_bits/high_bits. So every
thread timer read as "time of last start": thread_timer_delta() gave wall-clock time, blocked threads
were billed as if running (noticed in 0058), sched_usage grew without bound and every timeshare thread
decayed to MAXPRI_THROTTLE (phone log 0066: backboardd p4/55, launchd p4/31, SpringBoard p4/47...).
Priorities no longer meant anything: backboardd's HID thread queued behind fairplayd/softwareupdated.
The Leo build already has the correct accessors; use them for ARMPBA8 (phone and QEMU lab) too.
```

### 0071 galaxys lab: RealView_getc must not spin when the UART is empty

```text
serial=3 starts serial_keyboard_poll (MAXPRI_KERNEL), which calls _serial_getc every 16 ms and expects
-1 at once when nothing is pending. RealView_getc instead polled the PL011 flag register up to 0x80000
times; under QEMU every read is an emulated MMIO access, so the thread took ~95% of the CPU (tick
histogram, 0070: pc in RealView_getc on 450-560 of ~550 ticks per 10 s). Return -1 when RX FIFO is
empty, like GalaxyS_getc on the phone.
```

### 0079 galaxys: copypv copies user memory with copyin/copyout; copyinframe restores thread->recover

```text
Phone log 0078: panic "Kernel stack memory corruption detected" in copypv (voiced read() of a
compressed file: decmpfs -> cluster_copy_upl_data -> uiomove64 -> copypv), right after voiced was
killed. Two bugs meet there:
1. copypv tests the same condition twice, so a physical source with a user virtual sink (every
   read() through a UPL) is copied with plain bcopy: no fault recovery, privileged stores that
   ignore user page protection.
2. copyinframe (OSBacktrace; a DEBUG kernel calls it on every UPL create/commit) sets
   thread->recover and never clears it, and its error path does not pop r4. A later kernel fault
   without its own recovery (here: bcopy to a user page of the dying voiced) "recovers" into
   _copyinframe_error, which returns with the wrong stack: the canary check in copypv fires.
copypv now uses copyout/copyin when one side is user virtual (bcopy only for kernel/physical
pairs) and returns KERN_FAILURE on a fault; copyinframe restores the previous recover on both
paths and pops r4 on error.
```

### 0085 galaxys: enable_preemption must give the caller its interrupt state back

```text
_enable_preemption masked IRQ/FIQ first and only then read cpsr to see whether the caller had interrupts
enabled. It therefore always took the "interrupts were off" exit: it returned with interrupts disabled and
never checked for a pending preemption. Every spinlock unlock and every IOLog left the thread with IRQs off;
the next IOSleep then busy-waited for its whole duration (_clock_delay_until_deadline spins when interrupts
are off) and nothing else on the CPU ran. Found because the SGX540 LISR poll (thread calls) never ran while
the bring-up thread slept.

xnu-hd2 has the right code, for BOARD_CONFIG_QSD8250_LEO only; use it for every board, together with its
missing compare in irq_restore_kernel (the preemption count was loaded but not tested).

With interrupts on, _clock_delay_until_deadline asks ml_delay_should_spin, which was a stub returning FALSE on
ARM: IODelay(1) became a sleep of about a timer tick, and the PIO SD drivers (one IODelay per word) crawled.
Spin below 100 us (x86: 10 us; these drivers bit-bang and poll with delays of 1 to 50 us).
```

### 0086 galaxys: fix the upgrade paths of the ARM rw locks

```text
Two bugs that need another thread to run while a rw lock is held, so they stayed quiet until 0085 made kernel
preemption work. First iOS boot with it: panic in vm_fault, "lck_rw_lock_shared_to_exclusive(): lock not held".

- lck_rw_try_lock_exclusive tested 0xffff0009 and missed bit 2 (want_upgrade): it also took a lock that another
  thread held exclusively after an upgrade. Test 0xffff000d, as lck_rw_lock_exclusive does.
- lck_rw_lock_shared_to_exclusive with other readers present jumped to lck_rw_lock_shared_gen: one more shared
  count and the lock address as the result. lck_rw_lock_shared_to_exclusive_gen exists in locks_arm.c but nothing
  referenced it; jump there.
```

### 0104 galaxys: room for all arguments of a system call

```text
struct uthread kept 8 words for the arguments of a system call on ARM. psynch_cvwait, psynch_cvsignal and psynch_cvbroad
have 11: the words 8 to 10 went into uu_ap and uu_rval, and unix_syscall clears uu_rval before it makes the call. So
- pthread_cond_timedwait lost the nanoseconds of its timeout: 1.5 s became 1 s, and anything below a second became
  "0 s 0 ns", which means no timeout at all: such a wait never ended unless somebody signalled;
- pthread_cond_signal lost its flags.

Seen as: the I/O thread of CoreAudio never came back from its first wait for the next cycle, mediaserverd hung with the
first sound, killed itself after 15 to 30 s, and SpringBoard, which waited for it, was killed too ("respring").
```

## 0003-ios6-userland

### 0005 decmpfs: built-in zlib decompressors for HFS+ compression types 3 and 4

```text
iOS rootfs files (incl. /sbin/launchd) are HFS+-compressed; Apple handles them in the
AppleFSCompressionTypeZlib kext which is not in xnu. Original implementation (galaxys port).
```

### 0006 pmap: expose the commpage read-only at 0xFFFF1000 for iOS 6 userland

```text
iOS 6 dyld/libSystem read _COMM_PAGE_CPU_CAPABILITIES at 0xffff1020; the lab kernel only
mapped 0x40000000 (darwin-on-arm) and 0xffff4000 (iOS 7). Same page, same protections.
```

### 0009 lab: boot-arg galaxys_ios6=1 keeps the iOS 6 address layout with the 64-bit wire ABI

```text
With ios7lab_vmabi=1 the lab moved the shared region to 0x2c000000 and the stack below
0x2be00000 (iOS 7). iOS 6 dyld loads at 0x2fe00000, inside that range, so entering the
shared region into the task failed silently and every shared-cache access faulted.
```

### 0018 galaxys: keep dirty slid shared-cache pages resident instead of paging them out

```text
Under memory pressure on the phone (384 MiB) vm_pageout_scan queued a dirty page of the
slide object for pageout and the iothread panicked ("slid page ... not allowed on this path").
Discarding such pages broke processes; they are reactivated (kept resident). Phone only.
```

### 0029 galaxys: workqueue timer adds a thread when all threads are blocked (D-019)

```text
installd (both workers blocked in sync calls to lsd) never got a third thread for lsd request:
the timer saw a "recently blocked" thread and one active thread used the only constrained slot.
```

### 0031 galaxys: accept MACH_PORT_TEMPOWNER / IMPORTANCE_RECEIVER (D-020)

```text
iOS 6 libxpc sets MACH_PORT_TEMPOWNER (4) on a new connection port; xnu-2050 returned
KERN_INVALID_ARGUMENT, libxpc logged "Bug: libxpc + 8339" and never sent the message:
lsd waited forever for installd (MobileInstallationLookup), SpringBoard for lsd.
No importance donation here: check the receive right and succeed.
```

### 0032 galaxys: skip msync of the slid shared cache object; dump layer-0-off SwapEnd

Partly in 0007-display.

```text
On reboot vfs_unmountall -> ubc_msync reached the slid shared cache object and panicked
"Objects with slid pages not allowed". Slid pages are never written back: report nothing to
clean. Also dump the iOS 6 SwapEnd words when SpringBoard turns layer 0 off (diagnostic).
```

### 0044 galaxys: maxproc 512 / maxprocperuid 341 on 32-bit ARM (D-022)

```text
MASTER.arm builds with maxusers 2 (bsmall): NPROC = 20 + 16 * 2 = 52, maxprocperuid = 26, and
bsd_scale_setup only scales LP64 kernels. iOS 6 runs more than 52 processes and most of its
daemons and every app run as mobile: fork/spawn fail ("proc: table is full"), launchd keeps
respawning jobs and apps such as Setup are never started. Use iOS-like limits.
```

### 0045 galaxys: iOS 6 syscalls 440 memorystatus_control, 441/442 guarded open/close, 444 change_fdguard (D-023)

```text
The xnu 10.8 tree ends at 439; iOS 6 libsystem_kernel calls 440-444. imagent, itunesstored,
securityd, locationd, CommCenterClassic, awdd open files with guarded_open_np and die with SIGSYS,
launchd respawns them endlessly. Implement the fd-guard calls without guard enforcement (plain
open/close, change_fdguard succeeds) and memorystatus_control as a successful no-op.
```

### 0061 galaxys: kern.monotonicclock sysctl (CoreTime, CoreLocation)

```text
Phone logs 0058b/0059 and QEMU: timed, locationd and UserEventAgent log "CoreTime: error occurred, no mib
to monotonic clock conversion" ~18 times per boot. CoreTime (TMCommonGetKernelMonotonicClock) does
sysctlnametomib("kern.monotonicclock") and reads a 32-bit count of seconds since boot (it adds 0.5 s,
the resolution midpoint). On an iPhone the PMU driver publishes it from its RTC; there is no PMU
driver here, so publish uptime from the kernel clock. The port never sleeps, so uptime is monotonic.
```

### 0065 galaxys: decode mach_vm_deallocate/mach_vm_protect traps like iOS passes them

```text
QEMU run with 0064: accountsd calls vm_remap 40 times per life for the libobjc block trampoline page and
every call fails with KERN_NO_SPACE: libobjc vm_allocate()s two pages, vm_deallocate()s the second and
remaps the trampoline text there (fixed address), but the page is still mapped. imp_implementationWithBlock
then gives CoreData a NULL IMP and accountsd jumps to pc 0 (36 crashes per phone boot).

Cause: iOS passes the Mach VM traps in registers as 32-bit words (iOS ABI, 64-bit values not aligned):
target, address lo/hi, size lo/hi [, set_maximum, new_protection]. This kernel's mach_vm_address_t and
mach_vm_size_t are 32 bits, so the native argument structures read size = address high word = 0.
mach_vm_deallocate(size 0) and mach_vm_protect(size 0) return KERN_SUCCESS and do nothing: on the phone
and in the QEMU lab every user mach_vm_deallocate leaked and every mach_vm_protect was ignored. The Leo
build already decodes the wire (ios7leo_vm_deallocate64/protect64); vm_allocate (trap -10) on ARMPBA8
too (ios7lab_vm_allocate). Do the same for traps -12 and -14 when ios7lab_vmabi=1.
```

## 0004-ios6-services

### 0025 galaxys: AppleMobileFileIntegrity entitlement lookup for iOS 6 (D-033)

```text
iOS 6 SecTaskCopyValueForEntitlement reads entitlements through the AMFI IOService (selector 0 pid,
selector 1 audit token). Without it backboardd refuses SpringBoard check-in and launchd stops it.
Source: work/galaxys/GalaxySAMFI.cpp, included from IOS7LabDisplay.cpp.
```

### 0047 galaxys: accept Sandbox __mac_syscall without Sandbox.kext (D-024)

```text
There is no Sandbox MAC policy in this kernel, so every sandbox call fails with ENOPOLICY.
mDNSResponder exits 71 on "sandbox_init error Policy not found", tccd aborts after sandbox_init,
and launchd respawns both every few seconds. Without the policy nothing is enforced anyway:
answer the Sandbox calls libsystem_sandbox makes with success and fill their outputs: check
reports allowed, extension issue gets a dummy token, consume a handle. Others stay ENOPOLICY.
```

### 0059 galaxys: switch on backboardd logging, trace BKHIDXX calls

Partly in 0016-diagnostics.

```text
Log 0058b: touches reach backboardd and the CPU is ~95% idle, yet backboardd sends nothing to Setup.
backboardd has its own NSLog categories, enabled by the array BackBoardLogging in the
com.apple.backboardd preferences (touch, backlight, display, workspace, keyboard, multitouch-plugin;
BKDigitizer logs path collections and hit-test clients under "touch"). NSLog goes to ASL, which the
kernel already prints (0057). Right after launchd spawns backboardd, the kernel rewrites
/private/var/mobile/Library/Preferences/com.apple.backboardd.plist with BKNoWatchdogs (as the SD
image has it), BKDataMigratorLastSystemVersion 10B329 (without it backboardd starts DataMigrator and
holds SpringBoard back: phone log 0059) plus that array. galaxys_bklog=0 turns it off.
Backboardd routes events to the system app port while its backlight factor is 0 or below 1; the
factor is set by SpringBoard through BKHIDXX (MIG 6000000 SetBacklightFactorPending, 6000001
SetBacklightFactorWithFadeDuration). Every BKHIDXX request (ids 6000000-6000039) is logged for the
whole boot with its first body words (NDR, then the float arguments), at most 120.
```

### 0062 galaxys: empty syscfg service for MobileGestalt; no SDIO (Wi-Fi) devices

```text
Phone logs 0058b/0059 and QEMU: "libMobileGestalt __wait_for_match_block_invoke_0: giving up waiting for
match - runloop result is 3" ~10 times per boot, 6 of them followed by "__copySyscfgData_block_invoke_0:
Unable to get AppleDiagnosticDataAccess service". copySyscfgData looks up IOServiceMatching(
"AppleDiagnosticDataAccess"); when it is missing it waits up to 5 s for it (a CFRunLoop timeout) in
every process that asks (locationd, backupd, ...), then reads the property AppleDiagnosticDataSysCfg:
CFData of at least 24 bytes starting with the syscfg magic "gfCS". On an iPhone this is the NAND
syscfg block (serial number, region, ...). Publish the service with an empty syscfg: header only,
zero keys. No identifiers are invented; lookups of single keys simply find nothing.

Same logs: SpringBoard/lockdownd "WiFi: \"no-sdio-devices\" property not found", "WiFi device not found,
no WiFi untill a device is attached", lockdownd "MGCopyAnswer(kMGQWifiAddress) returned NULL". MobileWiFi
and MobileGestalt search the registry below IOPlatformExpertDevice for "no-sdio-devices" (4 bytes, nonzero
= the board has no SDIO Wi-Fi); without it they assume Wi-Fi exists and wait for it. There is no Wi-Fi
driver (the BCM4329 is not supported), so say so: set no-sdio-devices = 1 on the platform expert device.
```

### 0066 galaxys: refuse system sleep (no sleep/wake path on this port)

```text
With 0065 powerd works and after ~25 min idle asks for system sleep. IOPMrootDomain then runs
disk_sync_callout -> IOHibernateSystemSleep, which data-aborts (QEMU, night-dealloc.log). Even without
the hibernation code there is no sleep/wake path here (no wake source, no platform sleep), so the phone
would just go black for good. Treat it like the user sleep kill switch (SleepDisabled): the system
stays at full wake; display dimming stays powerd's business. Boot-arg galaxys_sleep=1 allows sleep.
```

### 0076 galaxys: display-scale 2 in /chosen, framebuffer dot pitch, AppleKeyStore lock state only

Partly in 0007-display.

```text
Phone log 0075 + photos: touch works (slide to set up moved), but
 - the keyboard, status bar text and the lock slider well are drawn at half size. libMobileGestalt
   __copyFrameBufferInfo (10B329) reads main-screen-scale with getDeviceTreeInt(
   "IODeviceTree:/chosen", "display-scale", 0) and the dot pitch with IOMobileFramebufferGetDotPitch
   (user client selector 7, one scalar out). Neither existed, so MG answers scale 0/1 while
   GraphicsServices falls back to 2.0 for 640x960: images made from the MG answer come out 1x.
   Set /chosen display-scale = 2 and answer selector 7 with 326 (the iPhone 4 640x960 screen class
   that iOS is shown; the panel itself is 233 dpi).
 - "Enter Passcode" after the slide: MKBGetDeviceLockState = IOConnectCallScalarMethod(AppleKeyStore,
   17, 0 in, 1 out) and returns -1 when the service is missing; SpringBoard then asks for a passcode.
   Publish AppleKeyStore whose user client answers only selector 17 with 3 (kMobileKeyBagDisabled:
   no passcode). Every other selector returns kIOReturnError, the code its clients get today
   ("Unexpected AppleKeyStore error: -536870212"), so keybags/classes stay unsupported (D-034).
```

### 0078 galaxys keystore: accept the user client open call (selector 0)

```text
Phone log 0077: with 0076 MobileKeyBag finds AppleKeyStore ("connect_to_service: Obtained connection")
but initUserClient calls selector 0 (no arguments) first and gives up on failure ("initUserClient:
Can't open user client"), so selector 17 was never asked: SpringBoard still thinks the device has a
passcode (profiled "Locking device"; after the slide the screen is blanked). Selector 0 with no
arguments now succeeds; every other selector except 17 still returns kIOReturnError (D-034).
```

### 0081 galaxys: switch on VirtualAudio logging in mediaserverd

```text
mediaserverd logs only "VirtualAudio_PlugIn.cpp[725]: HALIsInitingOrExitingListener(): CAException
thrown: nort" and nothing about why. VirtualAudio reads its log level from the preference
"logpriority" in the domain com.apple.audio.virtualaudio (error, warning, note, info, details,
minutiae; VirtualAudio 10B329 +0x86ec). Right after launchd spawns mediaserverd the kernel writes
that preference with "minutiae" for both mobile and root (whichever user mediaserverd runs as).
The ASL echo (0057) prints the messages. galaxys_valog=0 turns it off.
```

## 0005-s5pv210-platform

### 0012 galaxys: register the S5PV210_GALAXYS machine config

```text
New ARM machine config for the Samsung Galaxy S (GT-I9000, S5PV210, Cortex-A8).
Inherits the ARMPBA8 iOS userland ABI adapters (D-010), excludes RealView hardware code
(pe_realview.c, IOS7Lab* QEMU drivers and their registration), identity-maps the S5PV210 UART in locore.
```

### 0013 galaxys: S5PV210 platform expert (UART2, VIC0-3, PWM timebase/tick, framebuffer)

```text
Sources live in work/galaxys/ and are copied verbatim into pexpert/arm/.
```

### 0028 galaxys: calendar starts no earlier than the kernel build date (D-018)

```text
No RTC driver: the clock started at 1970, installd rebuilt its cache every boot and deadlocked with lsd.
```

### 0050 galaxys: keep kernel console until the first non-black iOS frame

```text
backboardd presents an empty black frame at start; during first-boot data migration nothing
follows, so the panel stayed black. Frames are now reported as presented but not copied to
the panel until one has a non-black pixel; until then the kernel console keeps drawing.
```

### 0052 galaxys: check every pixel before keeping the console; count black frames

```text
0050 sampled every 8th row and 4th pixel, so sparse content (text on black) could be missed and
the console would hide the UI. Scan every pixel, log skipped frames (first 10, then every 50th) with
the OR of all pixels, and let galaxys_keepcon=0 hand the panel to the first iOS frame as before 0050.
```

### 0053 galaxys: log iOS frame presents with time

```text
Only the 1st and every 500th present were logged, and logs with Setup on screen never reached 500:
it is unknown whether iOS redraws at all after the first frame (slider shimmer, touch feedback).
Log the first 60 presents with address and milliseconds since boot, then every 100th.
```

### 0056 galaxys: time stamp every RAM log line, drop obsolete trace lines

```text
The RAM log had no time, so the 6 minutes to Setup could not be broken down. Every line written to the
RAM log now starts with [seconds.milliseconds] from the PWM timebase (33.35 MHz). Lines of traces for
problems solved long ago (IOS7LAB except spawn trace, dyld_slide, exec_mach_imgact, vm_map_pmap_enter,
galaxys swap/pixels/ool/remap/amfi/ios6 syscall/statusbar/sandbox, the prefetch "Data/Stack execution"
false alarm and its 0051 trace) are no longer written to the RAM log or drawn on the console: about
half of all lines. UART still gets every character. galaxys_logall=1 keeps everything.
```

### 0089 galaxys: kernel log goes to the UART only with galaxys_uart=1

```text
Every kernel character, the lines filtered from the RAM log included, was sent to UART2 by polling, 87 us
each at 115200 baud and mostly with interrupts off. The phone has no UART jig. A log from the phone shows 11 to
40 percent of the clock ticks in GalaxyS_putc while iOS is in use, and lost ticks on top. The RAM log, the log on
the SD card and the screen console do not change.
```

## 0006-microsd

### 0015 galaxys: S5PV210 SDHCI2 microSD block device (M7), lab display adapter (M6)

Partly in 0007-display.

```text
Source lives in work/galaxys/GalaxySSDHCI.cpp; included from IOS7LabPL181.cpp (patch 0012)
and registered from AppleARMPE::start for BOARD_CONFIG_S5PV210_GALAXYS.
```

### 0055 galaxys: live RAM log on the microSD (no reboot to dump)

```text
Every log so far needed a reboot into U-Boot "Dump RAM log". The SD driver now finds the existing
file galaxys-xnulog.bin in the root of the FAT32 partition (long name, size 1 MiB, contiguous
clusters, inside the partition) and writes the RAM log region into it every 5 s: the header sector,
the new text sectors and the 64 KiB crumb ring. Only those 2048 sectors become writable; nothing
else on the FAT partition. Needs galaxys_sd_rw=1; galaxys_livelog=0 turns it off. Same byte layout
as the U-Boot dump, so tools/galaxys-xnulog.py reads it unchanged.
```

### 0060 galaxys: flush the live SD log on panic

```text
Phone log 0059b: the owner saw a panic, but the live log file (0055) ends ~5 s before it: the flush
runs on a 5 s timer, which never fires after a panic, and the battery pull clears the RAM log. The
SD driver is fully polled (IODelay, no interrupts), so Debugger() now calls galaxys_panic_flush once,
after the backtrace and panic dialog. It takes the transfer mutex if free; if the panic hit a transfer,
it resets the CMD/DAT lines and sends CMD12 first. It writes only the log file sectors.
```

## 0007-display

### 0024 galaxys: accept the iOS 6 SwapEnd payload

```text
iOS 6 IOMobileFramebufferSwapEnd submits 0xd8 bytes (transaction, layer surface IDs);
show layer 0 and always end the transaction (phone and QEMU lab).
```

### 0095 galaxys: a dark panel when iOS switches the backlight off, a longer first idle timer

```text
The lock screen seemed to hang after every boot. SpringBoard starts its 8 s idle timer before the first frame is drawn; the
boot is slower than that, so iOS switched the display off within a second of the lock screen appearing. There is no
backlight driver, so the panel kept the last picture, which did not react to touches until Home woke the display.
Now the FIMD window colour map paints the panel black while the backlight factor is 0 (nothing in memory is touched), and
an 8 s idle timer set before the first frame becomes 45 s, the time SpringBoard itself uses when unlocked.
Boot-arg galaxys_dark=0 turns both off. A panic always lights the panel.
```

### 0098 galaxys: remember the tile mode of a surface, so that iOS uses its frame surfaces again

```text
QuartzCore asks for its frame buffers with IOSurfaceBufferTileMode = true. We gave a surface that says it is not tiled
(selector 25) and refused to change that (selector 24), so a buffer never matched the next request: iOS asked for a new
one and kept the old ones, until all 8 were gone ("failed to allocate 640 x 960 IOSurface"). A frame without a buffer is
lost, but QuartzCore counts its changes as drawn: from then on one of the two buffers shows old parts of the picture and
the screen flickers (phone run 0097).
The mode is now stored and reported. The pixels stay linear; the GL plugin and the panel copy read them that way.
Also: a log of who takes and gives back the frame-sized surfaces, and a table once none is left.
```

### 0107 galaxys: shorter way from a touch to the panel: one vsync grid, frames without waiting

Partly in 0012-gpu-present.

```text
The timelines of phone run 0108 show where the 62 ms between the last frame under the finger and the first one after its
release go: SpringBoard switches vsync on and gets the first tick a full period later (16 ms), moves the page at the
second one (33 ms); backboardd, with a timer of its own in another phase, draws from 42 to 58 ms; the copy to the panel
takes until 62 ms.

- All clients get their ticks on one grid. The first tick after switching on is the last one of the grid, at once,
  unless the client has had it. A client never gets more than one tick a period.
- backboardd's ticks come 5 ms after those of the others, so what an application draws at a tick is on the screen in
  the same period.
- The present returns once the GPU copy is queued; a thread waits for its end. The next present waits for the last one.
  backboardd was blocked for 4 ms a frame. galaxys_async_present=0 brings the old way back.
- While the GPU works its interrupt status is read at every clock tick (1 ms), not at every third one.
```

## 0008-input

### 0048 galaxys: mXT224 touchscreen as iOS 6 HID event service (M9.1, D-025)

```text
New GalaxySTouch.cpp, included from IOS7LabHIDTouch.cpp for the Galaxy S build and registered
from AppleARMPE: polled S5PV210 I2C2 master, mXT224 object table / T5 / T7 / T9, single touch,
iOS 6 IOHIDEvent layout (16-byte header, 24-byte event base with timestamp).
```

### 0072 galaxys touch: iOS 6 IOHIDEvent base is 32 bytes (x/y were read as 0)

```text
Phone log 0071: backboardd logs every touch as "digitizer point: 0.000000 0.000000" although the
packet carries x=0x5582 y=0xf607. iOS 6.1.3 IOKit (dyld cache): _IOHIDEventCreateWithData copies each
event to object+0x20, and _IOHIDEventCreateDigitizerEvent stores x/y/z at object+0x40/0x44/0x48,
+0x64; _IOHIDEventCreateDigitizerFingerEvent twist +0x68, polar orientation +0x70. So the event base
is {size, type, timestamp, options, depth+3, 8 more bytes} = 32 bytes and position starts at +0x20,
not +0x18. Move the 8 spare bytes from the end (0056) to after depth; the event stays 104 bytes.
```

### 0074 galaxys touch: keep queue room for down/up, quiet backboardd touch log, trace when read

Partly in 0004-ios6-services, 0016-diagnostics.

```text
Phone log 0073 (after 0072 backboardd sees real points, e.g. 297,913 -> 395,931) but:
 - backboardd handles a touch 4-10 s late. Its "touch" NSLog category (switched on by 0059) writes
   six lines per event through syslogd (16% CPU). Drop "touch" and "multitouch-plugin" from
   BackBoardLogging; the kernel side trace shows the routing.
 - the 4 KB queue (17 events) overflows on a swipe and the "up" edge was dropped, so backboardd kept
   "is touching: 1". Moves are now enqueued at most every 40 ms and only while 4 slots stay free.
 - the 0054 mach message trace ran 1.5 s after the touch, before backboardd read it. Arm a 0.6 s window
   each time backboardd advances the queue head (12 windows), skip syslogd/notifyd/launchd messages.
```

### 0075 galaxys touch: read the chip every tick while a finger is down

```text
Phone log 0074: during a swipe the T5 messages came in bursts ~0.5 s apart (277.72 -> 278.19 -> 278.77),
the 50-tick fallback poll, because CHG was not seen low; SpringBoard got 2-3 points per swipe. While a
contact is down, read T5 on every 10 ms tick whatever CHG says.
```

### 0077 galaxys touch: diagnostics off by default (galaxys_touchdiag=1 brings them back)

```text
Phone 0075: touch works end to end (slide to set up moved, keys pressed). The per-event status log,
reader-head log, mach message trace windows (0054/0074) and thread samples on edges/queue-full were
for finding the path; they cost syslog/console time on every touch. Keep the first 4 down/up lines
and the queue-full warnings; everything else only with galaxys_touchdiag=1.
```

### 0082 galaxys: Home, Power and volume buttons as iOS 6 keyboard events

```text
The Galaxy S buttons (s5pv210-galaxys.dts gpio-keys, all active low): Power GPH2-6, Home GPH3-5,
Volume up GPH3-2, Volume down GPH3-1. The touch service (0048) polls them every 10 ms with a 20 ms
debounce and enqueues iOS 6 keyboard events into the same HID queue: Consumer page 0x0C, Menu 0x40
(Home), Power 0x30 (lock), Volume Increment 0xE9 / Decrement 0xEA. Event layout from IOKit 10B329
_IOHIDEventCreateKeyboardEvent: 40 bytes, the 32-byte iOS 6 base, usagePage and usage as 16-bit at
+0x20/+0x22, down at +0x24. A key that reads pressed at start is reported only after it was released
once. The service also lists the Consumer Control usage pair. galaxys_keys=0 disables the buttons.
QEMU (ARMPBA8): galaxys_keytest=N presses Home every N seconds (6 presses) through the PL050 service,
to check the iOS side without the phone.
```

### 0103 galaxys: a clock that does not overflow, a fast console, touch packets of iOS 6 in QEMU

Partly in 0002-arm-kernel-fixes, 0005-s5pv210-platform, 0012-gpu-present, 0016-diagnostics.

```text
- rtclock: timer ticks * 10^9 overflowed 64 bits after 553 s. The clock went back to 0, and everything that waited for
  a time stood still. The conversion is split into 32-bit parts now.
- video console: scrolling by one line copied the whole picture, 35 ms on the phone, with interrupts off. At the bottom
  the text goes on at the top now, with an empty line after the current one.
- "galaxys jerk N": a stop of 60 to 300 ms in the middle of a movement, with who used the CPU, the time in the SD card
  and the GPU, and where in user code the ticks fell ("galaxys jerk N code").
- GalaxySSGX: at the start, measure clearing, copying and blending with write-through (as all memory is mapped now) and
  write-back caches.
- IOS7LabHIDTouch (QEMU only): the touch packets had the layout of iOS 7, so iOS 6 never saw a touch, and backboardd could
  crash. galaxys_keyusage selects the key of galaxys_keytest.
```

## 0009-battery

### 0049 galaxys: battery as IOPMPowerSource (MAX17040 + MAX8998, M9.4)

```text
New GalaxySBattery.cpp, included from IOS7LabHIDTouch.cpp for the Galaxy S build and registered
from AppleARMPE: bit-banged I2C (read-only) to the MAX17040 fuel gauge and MAX8998 STATUS2,
polled every 20 s, published as IOPMPowerSource for SpringBoard and powerd.
```

### 0090 galaxys: run the battery charger and show the cable to iOS (D-042)

```text
The driver only read the charger: the current stayed at whatever the PMIC had, and iOS was told that no cable is
connected. Now the MAX8998 charger is set as Samsung's kernel does (475 mA from a PC port, 600 mA from a wall
charger told apart by the FSA9480, 4.2 V, stop when full, too hot or too cold), and iOS sees the real state.
The register write is limited to four registers and checked bit by bit on the bus. QEMU lab: a chip model
with galaxys_battery_sim=1. Host test: tools/tests/charge-test.sh.
```

### 0091 galaxys: set the charger again after a re-plug, quiet ADC reads

```text
Seen on the phone: without a cable the MAX8998 resets CHGR1/CHGR2 (0a 80) and takes no writes. The driver counted
that as failures and gave the charger up after five, so a later plug-in stayed at the default current without our
temperature and full stops. Write only with a cable in and forget failures at every plug-in. The chip model now
behaves the same way. IOMemoryMap::getVirtualAddress() logs a backtrace on every call: look the ADC address up once.
```

## 0010-sound

### 0080 galaxys: silent IOAudio2Device "Codec" for mediaserverd (D-035)

```text
Phone logs 0075-0079: with no IOAudio2Device the VirtualAudio HAL plug-in throws on init
("HALIsInitingOrExitingListener(): CAException thrown: nort"), mediaserverd deadlocks and kills
itself every 20-40 s, voiced follows, and SpringBoard kills itself after "InitializeSystemSoundPorts
posting message to kill mediaserverd" (log 0079: Setup language screen, then Apple logo, again).
GalaxySAudio.cpp publishes IOAudio2Device + IOAudio2DeviceUserClient with the iOS 6 protocol
recovered from the N90 IOAudio2Family and CoreAudio (registry keys, notification message, status
block with zero time stamps, stream ring buffers, methods 0-8). Output is discarded, input is
silence; time advances at 44100 Hz while IO runs. Boot-arg galaxys_audio=0 disables it.
```

### 0111 galaxys: sound: WM8994 codec, I2S0 and an endless DMA from the ring buffer iOS writes to

Partly in 0009-battery.

```text
Until now the audio device of 0080 threw the sound away. The output stream's ring buffer is now played by PDMA0 for ever,
without interrupts; the time stamps for CoreAudio come from the place the DMA has reached. The codec makes the bit clock
from the 24 MHz crystal. Speaker (mono) or, if plugged in, headphones; volume from the controls VirtualAudio sets. A short
start sound tells whether the hardware works before iOS is up. If anything does not start, the silent device stays.
The bit-banged I2C moves from galaxys_charge.h to galaxys_i2c.h; changing a pin is now safe against another bus on the
same bank.
```

### 0112 galaxys: sound: switch the codec's master clock on, measure it, and have a second source

```text
Phone run 0113: codec and DMA work, but the stream ran at 61953 Hz. XCLKOUT carried no 24 MHz: OTHERS was 0 and CLK_OUT had
its enable bit off, contrary to what we took for granted from U-Boot's source, so the FLL most likely had no reference. Both
registers are set now as Samsung's kernel does. The master clock is measured through the codec, EPLL / 4 is tried if the
crystal gives nothing, the codec's registers go into the log, and the start sound is played even at a wrong rate.
```

### 0113 galaxys: sound: forget the I2S request after every word, and check that the DMA waits

```text
Phone run 0114: a strange start sound, nothing from iOS. The DMA did not wait for the I2S at all: it went round the ring at
1846168 frames a second, which the old measurement took for 61943 Hz because it did not see whole rounds. The program flushed
the peripheral request once, at the start; Samsung's kernel does it after every word, and so do we now. The rate of the bus
is measured by hand-fed words, apart from the DMA; four ways to run the DMA are tried until one keeps to that rate, and a
rate other than 44100 Hz no longer means silence.
```

### 0114 galaxys: audio: iOS can set the controls, so the volume works

```text
Phone run 0115: the volume slider changed nothing. Method 2 of the IOAudio2Device user client was taken for "get control
value". CoreAudio 10B329 (+0x13f50) shows that it is "set": (control ID, new value) -> the value the driver took. We answered
with the old value, CoreAudio compared, found its change refused and told nobody. The value is stored now, within the limits
of the control. Method 6 is (stream ID, active), not a control. Every change of a control goes into the log.
```

### 0115 galaxys: audio: tell iOS when headphones are plugged in or taken out

```text
The driver went over to the headphones by itself, and iOS went on with the route, the volume and the name of the speaker. The
jack control (300) now has the state of the switch, and a change is sent as { 300, 'cval', value } to the notification port.
CoreAudio 10B329 (0x30e5b398, 0x30e59060) compares that value with the one it knows and tells VirtualAudio only if they differ. The driver takes level and
mute from the element of the present output: 1 headphones, 4 speaker. After a change it is silent until iOS has opened the new
element, so that the headphones do not begin with the level of the speaker; after 1.5 s it takes the other element's level. The
switch is looked at 4 times a second while nothing plays. Lab: galaxys_jacktest=N plugs and unplugs every N s, -1: plugged in.
```

### 0116 galaxys: audio: ringtones play in the headphones and on the speaker

```text
For ringtones and alarms iOS opens both outputs at once (phone run 0118: controls 307 and 315 both 0, category 'crnp'). The
driver played to one, so with headphones in nobody heard the phone ring. It now switches on both when iOS has opened both.

The codec has one digital level for the two outputs. It gets the level of the louder one, and the other is turned down in its own
output stage. The order matters, the ears must not get the level of the speaker: the outputs are off before a new pair of outputs
gets its level, and while both play the output stages go down before the common level goes up. If the headphones do not
start, the speaker plays alone. Registers of each combination are logged the first times. Lab: galaxys_bothtest=N opens both
outputs every other N s while headphones are in.
```

## 0011-gpu-driver

### 0083 galaxys: SGX540 bring-up probe (M8 option (b), step 1)

```text
New GalaxySSGX.cpp, included from IOS7LabHIDTouch.cpp for the Galaxy S build and registered from
galaxys_register_battery() (AppleARMPE.cpp has CRLF lines). 30 s after start it logs the G3D clock
and power state, switches the g3d clock and the G3D
power domain on (as Linux power-domain.c / pvr sysconfig.c do), reads the SGX540 ID registers at
0xF3000000, checks that the SGX timer counts and that BIF_DIR_LIST_BASE0 is writable, then switches
the GPU off again. galaxys_sgx=0 disables the probe, galaxys_sgx=2 leaves the GPU on.
```

### 0084 galaxys: SGX540 PowerVR services (DDK 1.8@869593) in the kernel (D-038 step 2)

```text
Builds the PowerVR services kernel part and the user-side srvinit of the TI DDK 1.8@869593 into the
Galaxy S kernel, with an XNU OS layer (sgx/GalaxySSGXOS.c), an S5PV210 system layer (sgx/GalaxySSGXSys.c)
and an in-kernel environment for srvinit (sgx/GalaxySSGXUM.c), whose bridge calls go straight to the
kernel dispatcher. The DDK sources are not part of the patch: tools/build-kernel.sh copies them from
local/sgx into sgx/ddk (tools/sgx-prep.sh); sgx/wrap/*.c include them, and everything compiles to
nothing without them. GalaxySSGX.cpp provides the kernel services the OS layer uses and, by default
(galaxys_sgx=3), runs the bring-up 30 s after start instead of the 0083 probe: services init, then srvinit,
which loads the SGX540 microkernel and waits for it to start, then a report of its host control block.
```

### 0087 galaxys: SGX540 transfer queue in the kernel, first GPU fills (D-038 step 2)

```text
Builds the DDK client library's transfer queue (3D core path) next to srvinit. After the 20 test commands the
bring-up creates a memory context and a transfer context, fills a 64x64 ARGB8888 surface and then a rectangle
that is not aligned to the 16x16 tiles, and compares every pixel (sgx/GalaxySSGXTQ.c). The QEMU stand-in does
the bookkeeping of transfer commands but draws nothing, so there the pixel check has to fail.
```

### 0100 galaxys: run the GPU at 200 MHz

```text
0084 moved the G3D clock from the 200 MHz the bootloader leaves to MPLL / 10 = 66.7 MHz, the start value in Samsung's
clock.c. But that kernel runs the GPU at 200 MHz: its cpufreq.c sets SCLK_A2M / 1, its SGX driver says 200000000.
It also keeps VDD_INT (BUCK2 of the MAX8998) at 1.1 V for that, and at 1.0 V for 100 MHz.
So: 200 MHz if the PMIC says 1.1 V or more, 100 MHz from 1.0 V, else 66.7 MHz as before. The voltage is only read,
never set. If it cannot be read, 66.7 MHz. Boot-arg galaxys_gpu_mhz=<200|100|66> limits the clock.
QEMU: with galaxys_battery_sim the model of the PMIC says 1.1 V, without it nothing is known.
```

### 0101 galaxys: a RELEASE kernel that is optimised

Partly in 0001-build, 0002-arm-kernel-fixes.

```text
This tree sets -O0 for every ARM configuration, RELEASE too (ARM64, i386 and x86_64 have -O2). RELEASE is -O2 now.
DEBUG stays as it was, with its asserts.

OSMemSet and OSMemCopy of the SGX glue wrote one byte at a time; the DDK clears every new buffer with OSMemSet, and
on the phone it was the second hottest function. They use memset, and memcpy for word-aligned pointers, now: these
only do aligned stores there, which strongly ordered mappings accept.

The SGX sources are always built with DEBUG: the microkernel was, and its structures are larger then (phone run 0102).
The GPU model for QEMU reports the sizes of the real microkernel now, not a copy of ours.

The TLB flushes had a dsb only after the invalidation. Without one before it, a table walk can still read the old
entry from memory; optimised code leaves less time for the store to get there.

QEMU only: the PL181 driver no longer waits 1 us after each word it has moved.
```

## 0012-gpu-present

### 0088 galaxys: the SGX540 scales the iOS frames into the panel buffer (D-041)

```text
iOS draws 640x960 frames, the panel shows them at 480x720. Until now the CPU copied every frame (nearest
pixel, into uncached memory) while the display lock was held. Now the GPU's transfer queue does it with a
bilinear filter: the surface pool and the panel buffer are mapped into the GPU's address space once, a frame
is one queued blit. The CPU copy stays as the fallback until the GPU has passed a scaling self-test, and for
good after a timeout, an error or a wrong picture (sampled on the first 8 frames and on every 100th).
Boot-arg galaxys_gpu_present=0 keeps the CPU copy. In the QEMU lab the frame goes to an offscreen buffer and
the stand-in scales it with a CPU loop; galaxys_gpu_fault=1|2 there breaks the picture or the completion.
```

### 0096 galaxys: memory of a user process for the GPU (D-043, step 4)

```text
iOS draws its UI into IOSurfaces. PVRSRVWrapExtMemory maps such memory for the GPU where it is; for that the kernel has
to keep the pages in place and list them (OSAcquirePhysPageAddr).
With galaxys_gl bit 16 the GPU writes the frames of iOS. The CPU keeps old cache lines of them, so the caches are
cleaned before the kernel itself reads a frame: the search for the first picture, the copy by the CPU, the checks.
```

### 0097 galaxys: repeat a frame with a wrong picture; slow GPU stand-in

```text
On the phone (0096) a frame was copied to the panel while the GPU was still drawing it. The check saw a wrong picture
and the CPU took over for good, at 90 ms a frame. The cause is fixed in the GL plugin. Here: a wrong picture is copied
once more, and the GPU is given up only after three wrong ones in a row.
QEMU: galaxys_sgx_slow=<ms> lets the stand-in report a finished render that much later, as a real GPU does. Without it
nobody ever has to wait there, and a missing wait goes unnoticed.
```

## 0013-gpu-for-processes

### 0092 galaxys: load our own GL plugin instead of GLEngine (D-043, step 1)

```text
OpenGLES.framework dlopens <its bundle>/GLEngine.bundle/GLEngine and takes its whole GL from there. The path is a
string in the dyld shared cache. When dyld maps the cache, the kernel replaces it with a path of the same length that
leads to /private/var/GLENGINE, and wires that page so that it is never read from the card again. The file on the
read-only system partition is not touched and the page is not marked dirty. The plugin itself (userland/gleng) is part of
the kernel image and is written to the data partition once that is mounted, if it is missing or different.
/dev/gx: for now a write to it is one line in the kernel log. galaxys_gl=0 turns all of this off; a kernel built
without the plugin behaves as before.
```

### 0093 galaxys: user processes reach the GPU through /dev/gx (D-043, step 2)

```text
/dev/gx carries the PowerVR services bridge for user processes, as /dev/pvrsrvkm does on Linux: the parameters are
copied in and out, the caller is known by its pid, and memory behind a services handle can be mapped into the process.
When a process ends, its connection is closed and the resource manager frees what it left. The in-kernel clients
(srvinit, the transfer queue that scales the iOS frames) keep working beside it: who the caller is belongs to the
bridge call that holds the lock.
GPU memory that a process maps becomes normal uncached memory (it was strongly ordered, where unaligned accesses
fault), so the barriers of the services code are real now.
```

### 0094 galaxys: GPU state on request of a user process (D-043)

```text
Phone run 0093: the GL frames completed without an error, but no pixel was drawn, because the plugin had never asked for
the 3D part. The stand-in in QEMU had completed such commands without a word. It now reports a scene that ends without
colour output, and says which commands contain a render. GXIOC_REPORT writes the state of the GPU to the kernel log.
```

## 0014-power-off

### 0099 galaxys: switch the phone off when iOS shuts down

```text
"Slide to power off" left a black screen with the blinking tick square. Three reasons:
- ubd never ended, not even by SIGKILL: it sat in gethostuuid(), which waits in the kernel, without a way out, for
  IOPlatformUUID. Nobody published it here. Now AppleARMPE does.
- launchd gives every job 20 s to end (mediaserverd once used them up). Jobs that got SIGTERM from launchd are now
  killed 6 s after backboardd, the owner of the screen, got its own.
- the halt function did a reset for "halt" as well. Now it clears PS_HOLD (0xE010E81C bit 8), which tells the PMIC to
  cut the power; the same register and bit as in U-Boot (aries.c power_off) and Linux (s5pv210-aries.dtsi).
Before that the RAM log goes to the card once more, so that the log shows the end of the shutdown.
QEMU: galaxys_offtest=N sends SIGTERM to launchd N seconds after the HID service is opened.
```

## 0015-fault-loops

### 0117 galaxys: end a process that faults in a loop

```text
Phone run 0119: CommCenterClassic called abort(). Its SIGABRT did not end it, abort() then blocked all signals but SIGILL and SIGTRAP
and ran into pc 0. The SIGSEGV for that fault was only marked as pending, the thread went back and faulted again, 600 times a
second, and filled the log.

- A signal for a fault is delivered even if the thread blocks it or the process ignores it, with the default action (as the kernel
  already does for a stack overflow, and as Linux does).
- The same fault of a thread is printed 3 times, no more. If it comes back after that and the process has no handler for it: the
  signal state is logged once and SIGKILL sent; if that does not end it, the thread is terminated.
- A thread that sends itself SIGABRT gets it, also if it is marked as aborted: check_actforsig refuses such threads and
  psignal_internal then drops the signal without a word. Whether that is what happened on the phone is not known yet; the log now
  says it, and shows who called abort().

launchd is left alone. Lab: galaxys_faulttest: 1 loses the SIGABRT of backupd, which aborts in every boot; 2 also leaves out the
forced signal, 4 also SIGKILL.
```

## 0016-diagnostics

### 0007 trap: print the string at r0 on user undefined-instruction traps (dyld halt message)

```text
Lab diagnostics: dyld reports fatal errors via a trap in _dyld_fatal_error with the message
in r0; without a console fd the text is otherwise invisible.
```

### 0008 shared_region: print map/slide results (lab diagnostics)

```text
SHARED_REGION_TRACE_* are compiled out in this tree; the iOS 6 dyld bring-up needs to see
why the shared cache is rejected.
```

### 0016 galaxys: diagnostics for fatal user data aborts

```text
Prints vm_fault result, the map entry at DFAR and a frame chain (phone target only).
Applies after 0007 and 0010 (same file).
```

### 0020 galaxys: trace big OOL receives; print syslog messages received by syslogd

```text
Diagnostics for syslogd walking past the end of the launchd log buffer (phone only).
```

### 0021 galaxys: trace user vm_remap results

```text
Diagnostics for execution from rw pages in mediaserverd/backboardd (phone only).
```

### 0022 galaxys: print user threads when the kernel log stops growing

```text
Diagnostics for the silent stop after launchctl starts (phone only).
```

### 0023 galaxys: kernel event crumbs into the RAM ring

```text
Silent freezes (no IRQs, nothing printed): record syscalls, mach_msg, aborts and context
switches in the RAM ring (pe_s5pv210_galaxys.c) that survives a reset (phone only).
```

### 0026 galaxys: periodic user stack sampler (boot-arg galaxys_sample)

```text
Prints user pc/lr and the r7 frame chain of SpringBoard/backboardd threads every N seconds.
```

### 0027 galaxys: workqueue trace for one process (boot-arg galaxys_wqtrace)

```text
Logs WQOPS_QUEUE_REQTHREADS and the add-thread decision of workqueue_add_timer.
```

### 0030 galaxys: galaxys_msgtrace=<name> logs mach_msg sends (diagnostic)

```text
Logs msgh_id, size, remote port kind and result of the first 400 sends of processes whose
name starts with <name>. Used to see whether lsd ever sends its XPC lookup to installd.
```

### 0033 galaxys: launchd crash diagnostics (stack and data dump, launchd OOL receives)

```text
launchd dies reading past the end of a 3-page region. On a user data abort print 64 stack
words and the 64 words before the fault address; log launchd OOL receives >= 2 KiB.
```

### 0034 galaxys: trace launchd select() != 1 and non-zero 137100 replies (diagnostic)

```text
launchd kqueue demand thread logs "Bug: launchd + 16783: 0x3" in a tight loop: either
select() returned 3 / failed with 3, or the main thread replied 3. Print which (40 lines max).
```

### 0036 galaxys: show the last drawn surface when SwapEnd turns layer 0 off (diagnostic)

```text
From swap 8 iOS 6 CoreAnimation submits layer 0 with surface 0 and an empty rect while it
keeps drawing into offscreen surface 2 (lock/unlock every frame). To see what was drawn,
copy the last unlocked 640x960 BGRA offscreen surface into the primary framebuffer and show it.
```

### 0037 galaxys: pixel statistics of the surfaces SwapEnd shows (diagnostic)

```text
The phone shows a black screen even when the last drawn offscreen surface is copied to the
framebuffer. Log, for the first 24 shown frames, non-black pixel counts in five rows and the
centre pixel, for the copied surface and for the primary framebuffer.
```

### 0038 galaxys: sample SpringBoard/backboardd when SwapEnd turns layer 0 off (diagnostic)

```text
On the 1st, 2nd, 5th, 10th, 20th and 40th SwapEnd with layer 0 off print the user threads of
SpringBoard and backboardd (galaxys sample 1000+transaction), independent of galaxys_sample:
what is SpringBoard doing while it shows only a black background and never launches Setup.
```

### 0039 galaxys: trace status bar server messages (diagnostic)

```text
SpringBoard blocks in -[SBUIController init] -> [UIApp setStatusBarStyle:] -> UIKit MIG 33014 to
[UIStatusBarServer _serverPort] and never gets a reply. Log every send with msgh_id 33000-33099:
sender, the receiving task (its process name), receiver name, queued count and the result.
```

### 0040 galaxys: blank-swap samples list priorities, runnable threads and CPU hogs (diagnostic)

```text
SpringBoard's status bar server thread stays runnable inside the reply mach_msg while the main
thread waits for that reply: is it starved? Add sched_pri to sample lines and, with every
galaxys_sample_now, print every runnable user thread and the user threads with most CPU time.
```

### 0041 galaxys: runnable-thread samples show how long each waits for the CPU (diagnostic)

```text
thread timers are not maintained on this port (all report ~uptime). Print instead, for each
runnable user thread, ms since last_run_time, c_switch and sched_usage/cpu_usage; top list by
sched_usage. Also the thread currently on the CPU.
```

### 0042 galaxys: log process exits with status/signal (diagnostic)

```text
mDNSResponder, imagent, itunesstored, securityd, tccd, CommCenterClassic are spawned 5-16 times
per boot without a logged fault; the respawn churn keeps the CPU busy while SpringBoard waits.
Print every exit (first 150): name, pid, wait status, signal and exit code.
```

### 0043 galaxys: log BSD syscalls that land on nosys (diagnostic)

```text
securityd, imagent and itunesstored die with SIGSYS and are respawned over and over. Print the
process, syscall number and user pc/lr whenever the dispatcher selects nosys (first 100).
```

### 0046 galaxys: sample all threads when kill() sends SIGKILL (diagnostic)

```text
backboardd kills Setup.app with SIGKILL after its launch watchdog fires. Sample every thread
(galaxys_sample_now(2000 + n)) just before the signal is posted, for the first 6 SIGKILLs sent
to another process (all SIGKILLs are logged), to
see where the victim was stuck.
```

### 0051 galaxys: trace exec protection faults (entry and user registers)

```text
mediaserverd, backboardd and MobileStorageMounter execute from rw pages ("Data/Stack execution
not permitted"); mediaserverd then hangs and SpringBoard kills itself waiting for system sounds.
Print the map entry (range, protections, user tag, object/offset) and pc/lr/sp/ip/r0/cpsr.
```

### 0054 galaxys: trace where touch events go after a down/up

```text
Touch packets reach backboardd (the queue is drained) but Setup does not react. For 1.5 s after
each of the first 8 touch edges (set by GalaxySTouch, patch 0048), log the mach messages that
backboardd, SpringBoard and Setup send (id, size, receiving process, kernel object type), at most
40 per edge, messages to kernel objects left out. Thread samples (galaxys_sample_now) now include Setup by default.
```

### 0057 galaxys: ASL capture: whole message, mediaserverd always

```text
ASL escapes "[" and "]" inside values as "\[" and "\]"; the capture cut values at the first "]",
so messages such as mediaserverd's ">vad< ERROR: ... [tid ...]" lost their text. Values are now
unescaped up to the first unescaped "]", printed up to 300 characters, and mediaserverd joins the
senders that are always printed (audio is the next blocker, D-029).
```

### 0058 galaxys: CPU share per process every 10 s

```text
Log 0056: runnable threads wait 0.3-1.3 s for the CPU and timeshare priorities have decayed to 4,
but nothing tells where the CPU goes. Every 10 s (at most 360 times) print idle, kernel and the 8 busiest
processes as a share of the interval, from on-CPU time per thread (the thread timers on this ARM port
do not stop while a thread is blocked, so the per-thread computation_metered of thread_dispatch is used;
idle is what no thread used). If the kernel takes 5% or more, a second
line names its 3 busiest threads (thread, continuation, priority). galaxys_top=0 turns it off.
```

### 0063 galaxys: dump objc state on a user pc=0 crash (accountsd)

```text
accountsd crashes at pc 0 0.3 s after every start (36 times in phone log 0059, also in QEMU): CoreData
sends +_PFMOClassFactoryData to a class and objc_msgSend jumps to a NULL IMP. In the shared cache the
method is in a static CoreData method list with a nonzero IMP. To see where the NULL comes from, on a
prefetch abort at pc 0 (at most 3 times per boot, boot-arg galaxys_peek=0 disables) print the receiver,
its isa, the isa method cache entries for the selector in r1, the class_rw data, the shared region slide
range and the words of the CoreData method list around +_PFMOClassFactoryData. Read with copyin only.
```

### 0064 galaxys: trace failed user vm_remap calls

```text
QEMU run with 0063: accountsd crashes because a runtime-created metaclass has +_PFMOClassFactoryData
with IMP 0 in a heap method list (the static CoreData list in the shared cache is intact and slid).
A NULL IMP passed to class_addMethod is what imp_implementationWithBlock returns when libobjc cannot
vm_remap its trampoline text page from the shared cache. 0021 only logs successful remaps (first 40).
Log failed user remaps (and accountsd remaps) too: process, source, size, copy flag, result, and the source entry (submap?).
```

### 0067 galaxys: user backtraces of every thread when a process SIGKILLs itself

```text
mediaserverd hangs and is told to terminate by clients ("RPCTimeout message received to terminate ...
fig rpc timeout -- FigPlayerRemoteCreate", ReportCrash stackshot in /var/logs/CrashReporter), then it
SIGKILLs itself. Our stackshot has no user frames. At the self-kill, print for each thread of the task its
state, user pc/lr/sp and the r7 frame chain (copyin from the dying task itself), plus the shared cache
slide, so the hang can be symbolised against the dyld_shared_cache. At most 8 dumps per boot;
galaxys_ubt=0 disables. Diagnostic only, read-only.
```

### 0069 galaxys: cpu samples: scheduling mode, flags, run queue, queue counts

```text
With 0068 (correct thread timers) daemons with base priority 4 stay runnable at the dyld entry for the
whole QEMU run while the CPU is 95% idle. Print per runnable thread its sched_mode, sched_flags and run
queue, and per sample the processor state and the processor/fair-share/realtime queue counts.
galaxys_runq_line() prints the run queue itself (per-priority counts, highq, bitmap, threads whose
sched_pri differs from their queue); the 10 s top report calls it while 10+ threads wait (at most 20x).
```

### 0070 galaxys: clock-tick pc histogram (where the CPU really is)

```text
With 0068 the processor timers say idle 0% from early boot, while thread on-CPU
times (computation_metered) add up to 5-20%. Count, on every clock interrupt, user vs kernel mode,
the interrupted kernel pc and the current thread; galaxys_top_report prints a summary every 10 s
and, while the CPU is mostly busy (at most 20 times), the top kernel pcs and threads.
```

### 0073 galaxys: diagnostics copy only user addresses (fault dump panicked the phone)

```text
Phone, booter 40f6a096: fud faulted at 0xc0000008 (kernel half). The fault notes then dumped the words
below the fault address with copyin(0xbfffff08). This port's copyin treats any address >= 0x80000000
as a kernel address (bcopyinout.s: copyio_kernel, no fault recovery), so the read itself took a
kernel data abort in .Lcopyio_copy8_loop and the phone panicked at 147 s. Every diagnostic read of an
address taken from user registers or user memory (fault notes, 0063 peek, 0067 ubt, dyld message,
user backtrace, the 0040 sampler) now goes through galaxys_ucopyin/galaxys_ucopyinstr, which refuse
ranges outside [0, VM_MAX_ADDRESS). copyin itself is unchanged.
```

### 0102 galaxys: page faults with interrupts on, touch moves at full rate, a stall log

Partly in 0002-arm-kernel-fixes, 0006-microsd, 0007-display, 0008-input.

```text
A page fault ran vm_fault with interrupts off, and with it the whole read from the SD card, which this port does by
polling: no timer, no touch, no other thread meanwhile. In phone runs 0100 to 0104 more than half of the timer ticks
were lost while iOS started. Interrupts are switched on again now, for kernel faults if they were on before.

The touch driver dropped moves less than 40 ms after the last one, from the time when the CPU drew the screen (0074):
scrolling could not be smoother than 25 frames a second. The limit is 14 ms now.

The live log wrote the 64 KiB crumb ring to the card every 5 s. Only at a panic and at power off now
(galaxys_crumbflush=1 brings it back), and nothing at all without new text. While the card is busy with a write,
other threads run now; the driver used to spin.

New: "galaxys stall": 300 ms or more without a frame although the screen is touched, with what the time went to
(processes, idle, interrupts off, SD card), and where backboardd and SpringBoard wait. "galaxys irqoff": the longest
stretches with interrupts off every 10 s. QEMU: galaxys_swipetest=<s> swipes every 2 s.
```

### 0106 galaxys: even vsync, touch moves at 60 Hz, a timeline for the pause after a release

Partly in 0007-display, 0008-input.

```text
- The vsync timer was set to 16.667 ms after it had fired and sent its message, so it ran at 55 to 58 Hz with a
  wandering phase. It follows absolute deadlines now, and passes on the deadline as the time.
- The touch chip was asked every 10 ms and moves are at least 14 ms apart, so they came every 20 ms. While a finger is
  down it is asked every 4 ms.
- Phone run 0107: nearly every stop on an idle system comes after the finger has left the screen: about 65 ms without a
  frame, CPU idle. "galaxys jerk N marks" shows what happened then, in ms after the last frame: T messages of the
  chip (status), Q event given to iOS, V vsync, P present, F frame on the panel, and the process that got the CPU.
- The settings of the chip for touches (T8, T9) go to the log.
```

### 0108 galaxys: clear GPU memory through the cache; note short stops of the picture too

Partly in 0011-gpu-driver.

```text
- New memory for the GPU was cleared through its strongly ordered mapping, one bus access after another. It is now
  cleared through the cached one, before the cache flush that is needed there anyway. Every new texture pays for this.
- The jerk log only knew stops of 60 ms and more. Stops of 34 to 60 ms are two to three lost frames and can be seen:
  they get a line each (at most 150) if the CPU was busy for more than half of the time.
```

### 0109 galaxys: the panel waits for the GPU, not the program that draws; a profile of the time in a gesture

Partly in 0007-display, 0013-gpu-for-processes.

```text
- backboardd waited after every frame until the GPU had drawn it (8 to 9 ms on the phone, 0110), then showed it, then began
  the next one. /dev/gx has a new call (fence): "the frame is drawn into this surface, the display waits for it". The
  driver keeps the surface's sync object with the number of the render. A present of a surface with such a render returns
  at once; the present thread waits for the render, then copies the picture to the panel. The next present waits for all of
  that, so at most one frame is under way while the next is prepared. Only for surfaces that have been on the panel
  before: pictures for other programs are waited for as before. galaxys_gl bit 1024 (in the plugin): off.
- One line per gesture: time to the first frame, frames, how the distances between them are spread, CPU time.
- "galaxys prof": where backboardd and SpringBoard were at each clock tick during gestures (user pc, user lr, kernel pc).
```

### 0110 galaxys: a vsync message begins with the number of the frame, not with its time

Partly in 0007-display.

```text
The first 64-bit value of a vsync message is a frame counter. CADisplayLink skips a tick when
(int) (counter - counter of its last tick) < frame interval, and a new link begins with 0. We sent the time in ns: while its
low 32 bits were 0x80000000 and more, a new link skipped every tick, for up to 2.1 s, until the next multiple of 2^32 ns.
UIScrollView starts such a link when the finger leaves the screen, so after every second swipe the page stood still where it
was let go, although a new touch moved it (phone runs 0107 to 0111).
Now: the number of the period since the clock's zero. A link with a frame interval of 2 gets every second frame, too.
The line for a gesture says how long the finger was down and what followed the release.
```
