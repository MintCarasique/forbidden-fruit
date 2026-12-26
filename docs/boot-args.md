# Boot arguments

XNU takes them from the command line that the booter passes on. For the phone it is written into the booter when it is built:

```bash
GALAXYS_EXTRA_BOOTARGS="galaxys_gl=6160" bash tools/build-booter-sdcard.sh
```

`tools/build-booter-sdcard.sh` always gives `rd=disk0s2 galaxys_sd_rw=1 -v debug=0x8 serial=3 ios7lab_vmabi=1 galaxys_ios6=1
-galaxys-kprintf-fb`; `tools/run-lab-qemu.sh hd2 <seconds> <arguments>` takes them for QEMU. The kernel reads every argument below
itself; a value that is not given is the default.

## Needed for iOS 6

| Argument | Default | Meaning |
| --- | --- | --- |
| `ios7lab_vmabi=1` | off | the system call layout of iOS instead of the one of the published XNU |
| `galaxys_ios6=1` | off | the iOS 6 address layout under that ABI; needs `ios7lab_vmabi=1` |
| `rd=disk0s2` | | the root file system: second partition of the card |
| `galaxys_sd_rw=1` | 0 | the card may be written. Without it the card is read-only and the kernel log is not saved |

## Drivers: on, off, how

| Argument | Default | Meaning |
| --- | --- | --- |
| `galaxys_sd=0` | 1 | no microSD driver |
| `galaxys_sd_dma=0` | 1 | card reads by the processor, without DMA |
| `galaxys_sd_hs=0` | 1 | the card stays at 24 MHz |
| `galaxys_touch=0` | 1 | no touchscreen and no buttons |
| `galaxys_keys=0` | 1 | no buttons |
| `galaxys_touchirq=0` | 1 | look at the touch panel and the buttons with a timer instead of interrupts (D-098) |
| `galaxys_backlight=0` | 1 | iOS cannot set the brightness; the panel stays at full brightness and is not darkened either |
| `galaxys_vibrator=0` | 1 | no vibration |
| `galaxys_audio=0` | 1 | no sound device at all |
| `galaxys_sound=N` | 1 | 0: a silent device that only keeps time; 1: sound; 2: QEMU, the first clock source and DMA way are dead |
| `galaxys_mic=0` | 1 | 0: no microphone, the input is silence (D-079) |
| `galaxys_chime=1` | 0 | start sound on the speaker, to tell a fault of the hardware part from one of iOS |
| `galaxys_battery=0` | 1 | no battery driver |
| `galaxys_battery_ac=0` | 1 | do not tell iOS about a connected cable |
| `galaxys_charge=0` | 1 | never write to the power chip: the charger stays as U-Boot left it |
| `galaxys_stubs=0` | 1 | without the replacements for iPhone hardware that daemons ask for |
| `galaxys_camera=N` | 0 | Bits. 1: 60 s and 100 s after the start the kernel tries the camera at the back and writes what it saw into the log, with two small pictures: not for others. 2: the camera for iOS, with photographs in full size out of the chip of the camera. 4: a drawn picture instead of the camera, always so in QEMU. 8: all 30 pictures of a second where iOS asks for 15. 16: the processor turns the pictures of the preview, not the GPU. 32: photographs of 640x480, not in full size. 64: a computer at the cable may send commands to the chip of the camera (`tools/galaxys-usb.py camera`), while iOS does not use it (D-093) |
| `galaxys_cpu=1000` | 0 | the processor at 1 GHz instead of 800 MHz (D-091); 800 MHz for the time of a deep sleep (D-092) |
| `galaxys_sleep=N` | 0 | bit 0: iOS may put the whole phone to sleep when no cable is in; Home or Power wake it (D-086). Bit 1: the processor has no power meanwhile (D-087). Bits 8 and up: wake after so many seconds, for tests (`5121` = 1 + 20 × 256: 20 s) |
| `galaxys_modem=N` | 0 | bit 0: start the modem with `galaxys-modem.bin` and `galaxys-nv.bin` from the card; bit 1: its radio on; bit 2: open its AT terminal and try the commands of iOS (D-088); bit 3: radio on and terminal for iOS, then 1 and 2 do nothing (D-089); bit 4: CommCenter's own log in ours, masked; bit 5: try the modem's own multiplexer, which made its terminal dumb. During a sleep the modem stays in its network (D-092) |
| `galaxys_activate=0` | 1 | 0: lockdownd is left as Apple wrote it and reports the device Unactivated; 1: the two code changes of Legacy-iOS-Kit's iOS 6.1.3 hacktivation patch are made in the memory of `lockdownd`, so that its own short circuit reports Activated (D-090, needs no activation record) |
| `galaxys_time=N` | build date | seconds since 1970 for the clock at the start, if later than the build date |
| `galaxys_pclk_hz=N` | read from the chip | clock of the timers |

## Screen and GPU

| Argument | Default | Meaning |
| --- | --- | --- |
| `galaxys_sgx=N` | see right | 0: GPU left alone; 1: probe only; 2: probe and leave it on; 3: start the driver. Default 3 with the driver built in, 1 without it, 0 in QEMU |
| `galaxys_sgx_delay=N` | 5 | seconds from the start of the kernel to the start of the GPU driver |
| `galaxys_sgx_pm=N` | 100 | the GPU is switched off after N ms without work; 0: never (D-056) |
| `galaxys_sgx_irq=0` | 1 | ask the GPU every millisecond whether it has finished, as before 0128, instead of waiting for its interrupt |
| `galaxys_panelsync=0` | 1 | iOS draws to a clock of 60 Hz of our own, not to the panel's pictures (D-057) |
| `galaxys_flip=N` | 4 | panel buffers: 4 = a frame waits for its picture (D-060), 3 = a later frame replaces it (D-059), 0 = one buffer, the picture tears |
| `galaxys_watch=1` | 0 | measure how much of the kernel stack the GPU driver uses, at every call (D-097) |
| `galaxys_gpu_present=0` | 1 | the processor scales the frames of iOS, not the GPU |
| `galaxys_async_present=0` | 1 | iOS waits until a frame has been copied |
| `galaxys_gl=N` | 1 | GPU for processes, a sum of the bits below. The phone runs with 6160, or 6165 for a run with the tests |
| `galaxys_keepcon=0` | 1 | hand the screen to iOS at once; by default the text stays until the first frame that is not black |
| `galaxys_dark=0` | 1 | do not darken the panel when iOS turns the backlight off |
| `-galaxys-kprintf-fb` | off | kernel messages on the screen, until launchd starts; a panic is drawn too, until iOS has the screen |
| `galaxys_screenlog=1` | 0 | with it: messages on the screen until the first picture of iOS. Costs about 4 s of the start (D-054) |
| `galaxys_tall=1` | 0 | iOS gets a screen of 640x1064 instead of 640x960 and fills the panel, without the black bars above and below (D-074), applications too (D-075). 2: applications keep their bars |

Bits of `galaxys_gl`; 0 leaves Apple's software renderer alone:

| Bit | Meaning |
| --- | --- |
| 1 | the tests of the plugin, once at the start: the way to the GPU, OpenGL ES 2.0, what we added to it, OpenGL ES 1.1 |
| 2 | test: a child process ends with everything open, the kernel has to clean up |
| 4 | go on with the tests after one has failed |
| 8 | the GL test always cleans up |
| 16 | backboardd gets OpenGL ES, so the GPU draws the interface |
| 32 | the texture upload test, 15 s on the phone |
| 64 | textures through the GPU's own copy path instead of the processor |
| 128 | QEMU: backboardd plays system sounds |
| 256 | do not reuse freed texture memory |
| 512 | do not draw straight into the surface |
| 1024 | flush always waits for the frame before |
| 2048 | applications get OpenGL ES 2.0 and 1.1 and draw to their windows (D-058, D-062, D-097) |
| 4096 | the frame buffers of iOS hold 480x720, the size of the panel, instead of 640x960 (D-061); needs 16 |
| 8192 | set by the kernel with `galaxys_tall=1`: the frame buffers of the plugin are as tall as that screen (D-074) |
| 16384 | ask for a GL error after every call and name it in the log; without it once a frame (D-097) |

## Log

| Argument | Default | Meaning |
| --- | --- | --- |
| `galaxys_diag=1` | 0 | all costly diagnostics: processor time per process, a profile of the kernel, amounts read from the card, memory, jerks of the picture, iOS's own debug messages, the trace ring. Slows the system down |
| `galaxys_diag=2` | 0 | the light part: a line for every gesture (how far apart the frames were, what they cost), a profile of the two that draw, processor time every 10 s |
| `galaxys_uipri=N` | 33 | the threads of backboardd and SpringBoard do not sink below this priority under load (D-078); 0: they do, as in iOS |
| `galaxys_bootprof=N` | off | what the first N seconds of a start (120 at most) are spent on (D-053). Printed at the end of that time; read it with `tools/bootprof.py`. Does not need `galaxys_diag` |
| `galaxys_livelog=0` | 1 | do not write the log to `galaxys-xnulog.bin` every 5 s |
| `galaxys_crumbflush=1` | 0 | write the trace ring together with the log |
| `galaxys_logall=1` | 0 | keep every message; by default a list of chatty ones is dropped |
| `galaxys_uart=1` | 0 | the log on the serial port too; slow |
| `galaxys_ubt=0` | 1 | no stacks of processes that crash |
| `galaxys_audiolog=N` | 8 | how much the sound driver writes; 0: nothing |
| `galaxys_touchdiag=1` | 0 | messages of the touchscreen |
| `galaxys_sgx_dbg=N` | 0 | message mask of the GPU driver |
| `galaxys_sample=N` | off | every N seconds: what the threads of SpringBoard and backboardd wait for. Needs `galaxys_diag=1` |
| `galaxys_sample_name=S` | | another process for it, by the start of its name (then up to 400 samples instead of 40) |

## Tests, for QEMU

| Argument | Meaning |
| --- | --- |
| `galaxys_panelsim=N` | a panel with N pictures in 10 s, to test `galaxys_panelsync`; 0: none |
| `galaxys_panelstop=N` | it stands still from second N on |
| `galaxys_battery_sim=N` | a simulated battery: 1 normal, 2 almost empty, 3 the cable comes and goes, 4 the same with a computer at its end |
| `galaxys_jacktest=N` | headphones go in and out every N seconds; negative: always in |
| `galaxys_bothtest=N` | sound on the headphones and the speaker, switching every N seconds |
| `galaxys_keytest=N`, `galaxys_keyusage=N` | press a button every N seconds; which one (0x40 home, 0x30 power) |
| `galaxys_swipetest=N` | after N seconds: unlock, then swipe over the home screen |
| `galaxys_apptest=N`, `galaxys_apptap=X*1000+Y` | after N seconds: unlock, then twelve times: open the application whose icon is at X, Y (Notes: 91482) and leave it with Home |
| `galaxys_appslow=N` | the application stays open N times as long, 12 s each |
| `galaxys_handtest=N` | after N seconds: unlock, open Notes, new note, hold Shift with one finger and type three letters with another; then two fingers that move apart |
| `galaxys_offtest=N` | after N seconds: shut down |
| `galaxys_faulttest=N` | a process that faults for ever; bits: 1 make backupd do it, 2 without the first remedy, 4 without the second |

## USB (D-083)

| `galaxys_usb` | |
| --- | --- |
| 0 | no USB, the cable only charges (default in QEMU) |
| 1 | a computer at the cable sees an iPhone 4 with usbmux and can read the kernel's log at port 5140 (default on the phone); in QEMU usbmux runs over the second serial port |
| 2 | the same without the log |

## Bluetooth (D-084)

| `galaxys_bt` | |
| --- | --- |
| 0 | off (default in QEMU) |
| 1 | the chip serves iOS, with the firmware of this phone, and never sleeps (default on the phone); in QEMU the chip is `tools/tests/bt-chip.py`, see `BT=` in `tools/run-lab-qemu.sh` |
| +2 | the chip may sleep when iOS allows it |
| +4 | the firmware iOS brings goes to the chip as it is (made for another crystal, only for experiments) |
| +8 | BTServer's own detailed messages go into the log of the kernel (at most 4000). They hold names and addresses of devices around: only for looking for a fault, never for a log that is given away |
| +16 | on a link that others open the chip follows, as iOS wants it; without this it asks for the lead |

## Compass (D-081)

| `galaxys_compass` | |
| --- | --- |
| 0 | the sensor is left alone, iOS has none (default in QEMU) |
| 1 to 8 | the sensor serves iOS (default on the phone: 8, measured); the number says how the chip sits on the board: 1 to 4 on the front, turned by quarters, 5 to 8 on the back. In QEMU a field that turns |

## Light and proximity sensor (D-080)

| `galaxys_light` | |
| --- | --- |
| 0 | the sensor is left alone, iOS has none (default in QEMU) |
| 1 | both halves serve iOS (default on the phone); in QEMU an invented room: dark, a lamp, a window, the sun, and a hand that comes and goes |
| 2 | only light |

## Accelerometer (D-071)

| `galaxys_motion` | |
| --- | --- |
| 0 | the sensor is left alone, iOS has none (default in QEMU) |
| 1 | the sensor serves iOS (default on the phone); in QEMU an invented phone that turns every 6 s |

## Wi-Fi (D-063)

| `galaxys_wifi` | |
| --- | --- |
| 0 | off (default) |
| 1 | power and identification of the chip |
| 2 | start the firmware, ask for its version |
| 4 | search for networks (needs 2) |
| 8 | nothing any more (until booter 0149: join the network of `wifi.txt`) |
| 16 | stay on and serve `en0` (needs 4; D-066): iOS chooses the network in Settings (D-069) |
| 32 | look into the chip all the time instead of waiting for its interrupt (D-068), as before booter 0147 |
| 64 | the radio stays on all the time (D-073), as before booter 0155 |

The bits add up. Without 16: 40 s after the start of the kernel, once; the chip is switched off afterwards. With 16: 4 s after the start, for good. Names and addresses of networks are not logged, nor the password.

| `galaxys_air` | QEMU only; on the phone `en0` is always Wi-Fi |
| --- | --- |
| 0 | iOS takes `en0` for a cable (default) |
| 1 | iOS sees Wi-Fi with invented networks (D-069) |
| 4 | with 1: the event for a changed connection is empty, as before booter 0152 |
| 2 | with 1: begins inside the first of the invented networks |

Network, for tests:

| | |
| --- | --- |
| `galaxys_net=1` | QEMU only: `en0` on the LAN9118 of the emulated board; iOS reaches the internet through the host. 2: the connection is lost for some seconds now and then |
| `galaxys_net_log=1` | the messages of configd and wifid go into the kernel log. **They contain addresses**: not for logs that are published |
