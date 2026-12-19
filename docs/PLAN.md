# План порта iOS 6.1.3 → Samsung Galaxy S (GT-I9000)

Документ написан как техническое задание для исполнителя (человека или агента), который не участвовал
в обсуждении. Обоснования — в [DECISIONS.md](DECISIONS.md), хронология — в [JOURNAL.md](JOURNAL.md),
правила работы — в [../AGENTS.md](../AGENTS.md). Редакция: 2026-12-19.

Обозначения:
- **[АГЕНТ]** — может сделать исполнитель за компьютером.
- **[ЧЕЛОВЕК]** — нужны руки владельца устройства (прошивка, кнопки, кабель, фото экрана, microSD).
  Агент готовит инструкцию и команды, сам не выполняет; ждёт отчёта.
- **[РЕШЕНИЕ]** — точка, где агент останавливается, записывает варианты в DECISIONS.md и спрашивает
  владельца.
- «Критерий» — что должно быть показано (лог, скриншот, хеш), чтобы веха считалась закрытой.
  Статические проверки не считаются запуском (то же правило, что в xnu-hd2).

---

## 0. Контекст, который нужно знать до начала

### 0.1 Что уже известно о базовом дереве `references/xnu-hd2`

- Ветка `xnu/hd2-source` @ `8137aa25`, рядом удалённая ветка `origin/xnu/hd2-genericbooter` @ `36b5da2a`
  (файлы `BOOT-HANDOFF.md`, `AGENTS.md`). Апстрим — `HTC-Leo-Revival-Project/xnu`
  (`d5c85d9b`, сейчас 404) ← `darwin-on-arm/xnu` ← `winocm/xnu`.
- **Версия ядра — Darwin 13.0.0** (`xnu/config/MasterVersion`). Это линия iOS 6 (iOS 6.x = Darwin 13,
  iOS 7 = Darwin 14). HD2-автор поверх неё добавил адаптеры под iOS 7 userland
  (`osfmk/arm/ios7_compat.h`, `#if BOARD_CONFIG_QSD8250_LEO` в `kern_sig.c`, `pthread_synch.c`,
  `commpage.c`, `kern_exec.c`, `mach_msg.c`, `IOService.cpp`, `IOUserClient.cpp` и др.).
  Для iOS 6 часть этих адаптеров, вероятно, **не нужна или вредна** — см. M2.4.
- Всего `QSD8250_LEO` упоминается в 54 файлах (больше всего: `osfmk/arm/trap.c` и `pmap.c` по 21,
  `IOService.cpp` 14, `sched_prim.c` 13, `mach_msg.c` 11, `IOUserClient.cpp` 11).
- Готовые таргеты в `xnu/makedefs/MakeInc.def:123`: `S5L8920X S5L8922X S5L8930X ARMPBA8 ... QSD8250_LEO`.
  `xnu/machine_configuration` перечисляет debug/development/release для `armpba8`, `s5l8930x` и др.
- **Шаблон SoC-кода — `xnu/pexpert/arm/pe_s5l8930x.c`** (Apple A4): самсунговский UART
  (`ULCON/UCON/UBRDIV/UFCON/UFSTAT/UTXH/URXH`) и 4 VIC PL192 — как у S5PV210 (D-004).
  Есть также `iokit/.../AppleARMPlatform/AppleS5L8930XIO.cpp` (IOKit-платформа для A4).
- **Лабораторный таргет `ARMPBA8`** (QEMU `realview-pb-a8`): драйверы `IOS7LabDisplay.cpp` (PL111),
  `IOS7LabPL181.cpp` (SD), `IOS7LabHIDTouch.cpp`, `IOS7LabPointer.cpp` (PS/2). HD2-автор отлаживал на
  нём userland до железа — делаем так же (M3).
- **Контракт входа в ядро** (`osfmk/arm/locore.s`, `pexpert/pexpert/arm/boot.h`):
  - `r0` = физический адрес `boot_args`; MMU выключен (или в допустимом состоянии, см. `leo_handoff.h`).
  - `boot_args`: `Revision=1, Version=2`, `virtBase`, `physBase`, `memSize` (кратны 1 МБ),
    `topOfKernelData` (выровнен на 16 КБ; там locore строит TTB), `Boot_Video{v_baseAddr, v_display,
    v_rowBytes, v_width, v_height, v_depth}`, `machineType`, `deviceTreeP` (**виртуальный** адрес:
    `PA − physBase + virtBase`), `deviceTreeLength`, `CommandLine[256]`.
  - **Одна непрерывная область RAM** (`physBase`+`memSize`).
  - locore зашивает identity-map UART `0x7f600000` (это не наш адрес!) — нужен `#ifdef` под S5PV210
    (`0xE2900000`, секция 1 МБ).
  - Leo-путь дополнительно требует 128-байтную запись `/chosen/ios7lab-leo-handoff`
    (`leo_handoff.h`) — **для нашего таргета её не копируем**, пишем свою упрощённую проверку.
  - Перед прыжком: `DSB; ICIALLU; BPIALL; DSB; ISB`, кеши/MMU в известном состоянии.
- Диспетчер платформы: `gPESocDispatch.{uart_putc, uart_getc, uart_init, interrupt_init, timebase_init,
  handle_interrupt, get_timebase, timer_value, timer_enabled}` — именно эти функции реализует наш
  `pe_s5pv210_galaxys.c`.

### 0.2 Сборка (по вики darwin-on-arm, единственный задокументированный путь)

Источник: <https://github.com/darwin-on-arm/wiki/wiki/Building-Darwin>.
- Хост Linux (Debian/Ubuntu), пакеты:
  `dpkg-dev devscripts debhelper clang-3.4 llvm-dev uuid-dev libssl-dev libblocksruntime-dev
  libc6-dev-i386 gcc-multilib build-essential flex tcsh bison automake autogen libtool gobjc
  libdb-dev u-boot-tools qemu-system-arm`.
- `git clone https://github.com/darwin-on-arm/darwin-sdk.git && cd darwin-sdk &&
  dpkg-buildpackage -uc -B && sudo dpkg -i ../darwin-sdk_*.deb` (cctools/ld64/MIG для Linux).
- `arm-none-eabi-` toolchain — для загрузчика (GenericBooter), не для ядра.
- Ядро: `cd xnu && make TARGET_CONFIGS="debug arm armpba8" NO_DTRACE_SYMS=YES`
  → `BUILD/obj/DEBUG_ARM_ARMPBA8/mach_kernel`.
- Утилиты: `darwin-on-arm/image3maker`, `darwin-on-arm/dtc-AppleDeviceTree`,
  `darwin-on-arm/DeviceTrees` (`make` → `RealView.devicetree`), `darwin-on-arm/ramdisk`,
  `darwin-on-arm/GenericBooter` (`make menuconfig; make CROSS_COMPILE=arm-none-eabi-`), запасной
  генератор Image3 — `planetbeing/xpwn`.
- Хост владельца — **Windows 11**. clang-3.4 есть в Ubuntu 14.04 (trusty) — используем Docker-образ
  `ubuntu:14.04` (или WSL2 + chroot). Свежие clang не годятся без правок (старый XNU-код).

### 0.3 Загрузчик на телефоне (U-Boot aries)

Источник: <https://github.com/xc-racer99/u-boot-aries> (ветка `v2018.09-aries`) и её wiki.
- Сборка: `export ARCH=arm CROSS_COMPILE=arm-linux-gnueabi-; make s5p_aries_defconfig; make -j8`.
- Установка: `heimdall flash --KERNEL u-boot.bin` (заменяет ядро Android; IBL/PBL/SBL остаются
  стоковыми). **SPL Heimdall'ом/Odin'ом не шить — hard brick.**
- Умеет грузиться с OneNAND/MMC/SD, `extlinux/extlinux.conf` на vfat, есть `vidconsole` (то есть
  **U-Boot уже инициализирует FIMD и панель s6e63m0**), консоль `ttySAC2,115200`, DRAM 464 MiB.
  Linux-ядро он кладёт на `0x32000000`, FDT — `0x33000000`.
- Меню: Power+Home — boot menu на Galaxy S; Power+VolUp — recovery.
- Стоковый SBL не выключает кеши — U-Boot aries эту проблему не имеет.

### 0.4 Карта железа (из `references/linux-s5pv210/*.dts*`; проверять по TRM S5PV210)

| Блок | Физ. адрес | Прерывание (VIC/номер) | Комментарий |
| --- | --- | --- | --- |
| DRAM bank0 | `0x30000000` +80 МБ | — | вне XNU: framebuffer, загрузчик, DT, ramdisk |
| DRAM bank1+2 | `0x40000000` +384 МБ | — | **непрерывно** `0x40000000–0x57FFFFFF` → `physBase/memSize` |
| MFC carveouts | `0x43000000`, `0x51000000` по 32 МБ | — | только для Linux MFC; XNU может игнорировать |
| OneNAND (контроллер) | `0xB0600000` | — | 512 МБ–1 ГБ: загрузчики, KERNEL, EFS/IMEI (stl3). Не писать |
| CHIPID | `0xE0000000` | — | |
| Clock controller | `0xE0100000` | — | гейты UART/PWM/SDHCI/FIMD/I²C |
| PMU syscon | `0xE0108000` | — | poweroff/reset |
| GPIO (pinctrl) | `0xE0200000` | — | GPJ0-5 = IRQ тача, GPH3_4 = CD microSD |
| SPI0/1 | `0xE1300000`/`0xE1400000` | — | панель — **не** через них, а bit-bang GPIO |
| I²C0 / I²C2 / I²C1 | `0xE1800000` / `0xE1A00000` / `0xFAB00000` | I²C2: VIC1 #19 | тач MXT224 на **I²C2**, адрес `0x4a` |
| PWM timers | `0xE2500000` | VIC0 #21–25 | таймер ядра (TCNT/TCMP); PWM1 — вибромотор |
| System Timer | `0xE2600000` (по TRM; в mainline DTS нет) | VIC0 #26 (проверить) | альтернатива PWM |
| Watchdog | `0xE2700000` | | |
| RTC | `0xE2800000` | VIC0 #28/29 | |
| UART0–3 | `0xE2900000` + `0x400·n` | UART2: VIC1 #12 | **консоль — UART2 `0xE2900800`**, 115200 8N1 |
| SDHCI0 | `0xEB000000` | | встроенная moviNAND 8/16 ГБ (non-removable) — на первом этапе не трогать |
| SDHCI1 | `0xEB100000` | | Wi-Fi BCM4329 |
| SDHCI2 | `0xEB200000` | VIC1 #28 | **microSD**, 4 бит, CD GPH3_4, питание LDO5 |
| USB OTG (DWC2) | `0xEC000000` | VIC1 #24 | gadget; позже USBMux |
| DMC0/1 | `0xF0000000`/`0xF1400000` | | контроллеры памяти, не трогать |
| VIC0–3 | `0xF2000000` + `0x100000·n` | — | PL192, глобальный номер = 32·vic + n |
| G3D (SGX540) | `0xF3000000` (по vendor-ядру; проверить) | VIC2 #?? | GPU, M8 |
| FIMD | `0xF8000000` | VIC2 #0 fifo, #1 vsync, #2 lcd_sys | RGB 24 бит (`lcd_data24`), `invert-vden`, `invert-vclk` |
| G2D | `0xFA000000` | | 2D-ускоритель — кандидат для композитинга |

Периферия на i2c-gpio (bit-bang): MAX8998 (PMIC), WM8994 (звук), BMA023, MAX17040, FSA9480 (USB-свитч),
GP2AP002, тачкеи Cypress. Панель s6e63m0: SPI-gpio SCK MP04-1, MOSI MP04-3, CS MP01-1, reset MP05-5,
питание LDO7 (vdd3) и LDO17 (vci).

---

## 1. Стратегия

1. **Сначала воспроизвести эталон в эмуляторе.** Собрать `ARMPBA8` из `xnu-hd2` и загрузить в QEMU
   с darwin-on-arm ramdisk. Это проверяет toolchain, Image3, DeviceTree и загрузчик без железа.
2. **iOS 6 userland — сначала в QEMU.** Лабораторные драйверы `IOS7Lab*` уже есть. Так проблемы
   userland отделяются от проблем железа.
3. **Параллельно — железо от экрана вверх** (UART-джига нет, D-007). Свой таргет `S5PV210_GALAXYS` по образцу `pe_s5l8930x.c`,
   загрузка через U-Boot aries → наш booter → XNU.
4. **Минимум нового кода на старте дисплея:** унаследовать framebuffer, который уже поднял U-Boot
   (как HD2 наследует MDP DMA), собственный драйвер FIMD/панели — позже.
5. **GPU — отдельное исследование до попытки SpringBoard** (M8). Без GL UI iOS 6 может не подняться.
6. Каждая веха — наблюдаемый результат + запись в JOURNAL.md.

Граф зависимостей:

```
M1 (toolchain, ARMPBA8) ─┬─> M3 (iOS 6 в QEMU) ───────────────┐
                         └─> M2 (таргет S5PV210, сборка) ─┐   │
M0.5 (железо, U-Boot, отладка) ──> M4 (booter) ──────────────┴─> M5 (консоль/таймер/IRQ на телефоне)
                                                              └─> M6 (дисплей) ─> M7 (SD + rootfs) ─> M9 (тач, UI)
M8 (GPU-исследование) — параллельно с M5–M7, решение до M9
```

---

## 2. Вехи

### M0. Подготовка — выполнено (2026-12-19)
- [x] Цель, версия, базовая линия; `references/`; PLAN/DECISIONS/JOURNAL; git в корне.

### M0.5. Железо, безопасность и отладка без UART — [ЧЕЛОВЕК] при поддержке [АГЕНТ]
Цель: телефон с U-Boot aries, рабочие каналы отладки **без UART-джига**, бэкап EFS.

У владельца нет UART-джига (D-007). Каналы отладки, по приоритету:
- **Экран.** U-Boot aries сам включает панель; booter и ядро пишут в унаследованный framebuffer:
  цветные полосы-чекпоинты (как Leo checkpoints 1..11) и текстовую консоль `initialize_screen`.
  Владелец фотографирует экран.
- **Лог в RAM → microSD.** Ядро/booter пишут текстовый лог в фиксированный буфер в bank0
  (`0x34F00000`, 1 МБ (D-011; было ошибочно `0x34F00000`), magic + длина). После зависания — сброс (долгое Power / извлечение батареи
  на 1–2 с) → в U-Boot пункт меню «dump log»: `fatwrite mmc <n>:1 0x34F00000 xnulog.bin 0x100000`.
  Переживает ли DRAM сброс — проверить экспериментом в M0.5.8 (иначе — только экран).
- **USB mass storage U-Boot (`ums`)** — читать/писать microSD с ПК без извлечения карты.
- **USB fastboot в U-Boot** (если удастся включить `CONFIG_USB_FUNCTION_FASTBOOT` с Samsung OTG
  драйвером) — `fastboot boot`/загрузка файлов в RAM с ПК.
- Позже: CDC-ACM/USBMux в ядре (M9.5). Опционально владелец может купить UART-джиг
  (резистор 619 кОм + USB-UART 3.3 В) — это ускорит M4–M5, но план от него не зависит.

Ввода с клавиатуры в U-Boot нет (только меню кнопками громкости/Home/Power), поэтому все действия в
U-Boot — заранее заданные пункты меню/скрипты в нашей сборке U-Boot.

1. [АГЕНТ] `docs/hw/device-check.md`: что владелец должен проверить у купленного телефона
   (модель GT-I9000 в меню «О телефоне» и под батареей, версия прошивки, входит ли в Download mode
   Vol−+Home+Power, работает ли экран/тач, есть ли microSD-слот и карта ≤32 ГБ).
2. [АГЕНТ] `docs/hw/backup.md`: бэкап EFS. Нужен root на стоковом Android (CF-Root для конкретной
   версии прошивки) или кастомный recovery; `dd if=/dev/block/stl3 of=/sdcard/efs.img` (раздел
   уточнить по `/proc/partitions` и `mount`), PIT (`heimdall download-pit --output i9000.pit`).
   Хранить вне git. Отметить честно: U-Boot шьётся только в KERNEL и EFS не трогает, но телефон без
   бэкапа IMEI — риск владельца.
3. [ЧЕЛОВЕК] Проверка телефона и бэкап → хеши в `docs/hw/backup-hashes.txt`.
4. [АГЕНТ] `tools/build-uboot.sh` (Docker): `xc-racer99/u-boot-aries@v2018.09-aries`,
   `s5p_aries_defconfig` + наш фрагмент `tools/uboot/galaxys-xnu.config`: `CMD_GO`, `CMD_MD`, `CMD_FAT`,
   `FAT_WRITE`, `CMD_EXT4`, `CMD_BOOTM`, `CMD_USB_MASS_STORAGE`, по возможности fastboot. Патч меню
   (`tools/uboot/patches/`): пункты «XNU boot», «XNU probe», «dump log», «USB mass storage».
   Записать `CONFIG_SYS_TEXT_BASE`, номер mmc для microSD.
5. [ЧЕЛОВЕК] `heimdall flash --KERNEL u-boot.bin` (только KERNEL!), проверить меню на экране.
6. [АГЕНТ+ЧЕЛОВЕК] Пункт «XNU probe»: скрипт U-Boot копирует регистры FIMD и clock в RAM и пишет
   на SD: `cp.l 0xf8000000 0x34000000 0x100; fatwrite mmc 0:1 0x34000000 fimd.bin 0x400`,
   то же для `0xe0100000` (clock, 0x1000 байт) → разбор в `docs/hw/fimd-inherit.md`
   (адрес framebuffer из VIDW00ADD0B0 `+0xA0`, BPPMODE из WINCON0 `+0x20`, VIDTCON0–2, stride).
7. [АГЕНТ+ЧЕЛОВЕК] `tools/hello-fb/` (arm-none-eabi, bare-metal): закрашивает framebuffer полосами,
   пишет текст встроенным шрифтом, пишет лог в `0x34F00000`, делает программный сброс
   (`SWRESET` 0xE0102000 — проверить по TRM). Запуск: пункт меню → `fatload mmc <n>:1 0x40008000
   hello.bin; go 0x40008000`.
8. [ЧЕЛОВЕК] После hello — «dump log», проверить на ПК, сохранился ли буфер (выживание DRAM).

Критерий: фото экрана с полосами hello-fb; файлы `fimd.bin`, `xnulog.bin` с SD; известен адрес и
формат framebuffer. Бэкап EFS — по решению владельца (рекомендуется до первой прошивки).

### M1. Воспроизводимая сборка ядра (ARMPBA8) и загрузка в QEMU — [АГЕНТ]
**Статус 2026-12-19: выполнено** (кроме S5L8930X — не нужен). Как воспроизвести — [build.md](build.md);
лог загрузки — `docs/logs/m1-qemu-armpba8.txt` (launchd, fsck, getty), хеши — `docs/logs/m1-kernels.sha256`.
Факт: Docker-образ строится в WSL (Docker Desktop не нужен); исходный экспорт xnu-hd2 неполон —
см. таблицу патчей в build.md.

1. `tools/docker/Dockerfile` на `ubuntu:14.04`: пакеты из 0.2, `darwin-sdk` (.deb), `arm-none-eabi`,
   `qemu-system-arm`, `hfsprogs`, `image3maker`, `dtc-AppleDeviceTree`, `xpwn`. Все клоны — с
   зафиксированными коммитами в `tools/docker/versions.txt`.
2. `tools/build-kernel.sh <config> <board>`: копирует/монтирует `references/xnu-hd2/xnu` в рабочую
   копию **вне** `references/` (например, `work/xnu`, в `.gitignore`), запускает
   `make TARGET_CONFIGS="debug arm armpba8" NO_DTRACE_SYMS=YES`.
3. Чинить сборку по одной ошибке; все правки — патчами в `patches/xnu/NNNN-*.patch` (наш репозиторий),
   исходник в `references/` не менять. Типичные проблемы: генерация MIG-заголовков (`osfmk/mach`),
   `makesyscalls.sh`, `mkioconf`, пути `SDKROOT`, `-DKERNEL`, отсутствующие экспорты.
4. Проверка артефакта: `file`/`otool -h` (из darwin-sdk) → `Mach-O ... arm, V7`; размер; символы
   `_start`, `arm_init`.
5. Собрать `DeviceTrees` (`RealView.devicetree`), ramdisk darwin-on-arm, GenericBooter для RealView,
   Image3 (`krnl`, `dtre`, `rdsk`).
6. Запуск: `qemu-system-arm -machine realview-pb-a8 -m 512 -kernel GenericBooter/uImage
   -append "rd=md0 debug=0x16e serial=3 -v symbolicate_panics=1" -serial stdio` (без `-s -S`,
   если не нужен gdb).
7. Затем повторить для `QSD8250_LEO` — только сборка (проверка, что HD2-код компилируется нашим
   toolchain'ом), запуск не нужен. И для `S5L8930X` — тоже только сборка.

Критерий: `login:` или хотя бы `launchd` в серийном логе QEMU (`docs/logs/m1-qemu.txt`); три
`mach_kernel` (ARMPBA8, QSD8250_LEO, S5L8930X) собираются одним скриптом с нуля.
Тайм-бокс: 4 недели. **[РЕШЕНИЕ]** если не собирается — варианты: (а) macOS-VM с Xcode 4.6/5 + iOS 6
SDK, (б) современный clang + `cctools-port` (`tpoechtrager/cctools-port`) + `ld64` с патчами,
(в) запросить рецепт у автора xnu-hd2 / nfzerox (форк для iPod nano собирается — значит, рецепт
существует).

### M2. Таргет `S5PV210_GALAXYS` в дереве — [АГЕНТ] — собрано (2026-12-19, D-010)
Работа в `work/xnu` + патчи `patches/xnu/`. Каждый подпункт — отдельный патч.

1. **Регистрация таргета.** `makedefs/MakeInc.def`: добавить `S5PV210_GALAXYS` в
   `SUPPORTED_ARM_MACHINE_CONFIGS`, `ARCH_FLAGS_ARM_S5PV210_GALAXYS = -arch armv7`;
   `machine_configuration`; `osfmk/arm/PlatformConfigs.h`: `__ARM_PROCESSOR_CLASS_CORTEX_A8__`;
   `pexpert/conf/files.arm`: `pe_s5pv210_galaxys.c`, `galaxys_s5pv210_timer.c`;
   `pe_identify_machine.c`, `pe_init.c` — ветки `BOARD_CONFIG_S5PV210_GALAXYS`.
2. **`pexpert/arm/pe_s5pv210_galaxys.c`** — на основе `pe_s5l8930x.c`:
   - адреса из таблицы 0.4; UART2; клок-гейты через `0xE0100000` (CLK_GATE_IP3 для UART/PWM — по TRM);
   - VIC0–3: init (все маски, `VICxINTSELECT=0` → IRQ), `handle_interrupt` читает `VICxIRQSTATUS`,
     вызывает обработчик, пишет `VICxADDRESS` (EOI);
   - `PE_init_SocSupport_stub()` по образцу Leo заполняет `gPESocDispatch`.
3. **`galaxys_s5pv210_timer.c`** — PWM timer4 (без выхода на пин) как источник тиков и
   timebase; частота от PCLK_PSYS (66 МГц, проверить по `CLK_DIV0` в рантайме) с прескалером;
   `timebase_init`, `get_timebase`, `timer_value`, `timer_enabled`. Свериться с
   `leo_qsd8250_timer.c` по семантике (decrementer, `rtclock`, `etimer.c`).
4. **Аудит iOS 7-адаптеров.** Таблица `docs/ios7-compat-audit.md`: для каждого из 54 файлов
   с `QSD8250_LEO` — что делает блок, нужен ли для iOS 6 userland, для S5PV210 (`да`/`нет`/`проверить`).
   Правило: железо-специфичное — под свой `BOARD_CONFIG_S5PV210_GALAXYS`; ABI-адаптеры iOS 7 по
   умолчанию **выключены** (`ios7_compat_vmabi_enabled()` → 0), включаются только по факту поломки
   в M3.
5. **locore.** `#ifdef BOARD_CONFIG_S5PV210_GALAXYS`: identity-map секции `0xE2900000` (UART) и
   секции framebuffer в bank0 вместо `0x7f600000`; убедиться, что код до MMU не трогает
   несуществующие адреса.
6. **VM-параметры.** `osfmk/mach/arm/vm_param.h`, `arm_vm_init.c`: `virtBase 0x80000000`,
   384 МБ RAM, I/O-окна `0xE0000000–0xFBFFFFFF` через `ml_io_map`.
7. Сборка `debug arm s5pv210_galaxys` тем же скриптом.

Критерий: `mach_kernel` для `S5PV210_GALAXYS` собирается; `otool -l` показывает сегменты с
`vmaddr` от `0x80001000`; патчи применяются к чистому `references/xnu-hd2` скриптом
`tools/apply-patches.sh`.

### M3. iOS 6.1.3 userland в QEMU (лаборатория) — [АГЕНТ], IPSW даёт [ЧЕЛОВЕК]
**Статус 2026-12-19: критерий выполнен.** launchd iOS 6.1.3 стартует, 47 процессов запущены
(`docs/logs/m3-qemu-ios6.txt`, таблица — `docs/userland/daemons.md`, решения — D-008).
Как воспроизвести — `docs/build.md` §5. Осталось: разбор судьбы демонов, `backboardd` (вход в M8).

1. [ЧЕЛОВЕК] Положить свой `iPhone3,1_6.1.3_10B329_Restore.ipsw` в `local/ipsw/` (вне git).
2. [АГЕНТ] `tools/extract-rootfs.sh`: распаковать IPSW (zip), найти rootfs DMG, расшифровать ключом
   из The Apple Wiki (страница прошивки 10B329 для iPhone3,1; ключ записать в `local/keys.txt`, не в
   git), `dmg extract` (xpwn) → HFS+ образ → `local/rootfs/10B329.hfs`. Записать SHA-256.
3. [АГЕНТ] `tools/make-labroot.sh`: копия rootfs, правки:
   - `/etc/fstab` под наш диск; отключить демоны, требующие отсутствующего железа (CommCenter,
     baseband, BT, Wi-Fi, камеры, `lockdownd` — по одному, с журналом что и зачем);
   - verbose boot (`-v`), `launchd` с логом в консоль;
   - `MobileGestalt`/`IODeviceTree`: модель `iPhone3,1`, `N90AP` — проверить, какие ключи читаются
     из DeviceTree (`/`, `/chosen`, `/product`) и добавить их в наш DeviceTree.
4. [АГЕНТ] Загрузить в QEMU `realview-pb-a8` с ядром ARMPBA8 (`IOS7Lab*` драйверы, boot-arg
   `ios7lab_vmabi` пробовать в обоих значениях) и rootfs на PL181 (SD) или ramdisk.
5. Двигаться вехами: `launchd` стартует → `/bin/sh`/`bash` из своего набора → `configd`,
   `notifyd` → `backboardd`/`SpringBoard` (ожидаемо падает без GL — это вход в M8).
6. Проверить подпись кода: в ядре нет AMFI — убедиться, что неподписанные/перепатченные бинарники
   запускаются; если нет — разобрать `cs_enforcement` в `kern_exec.c`.

Критерий: лог в `docs/logs/m3-qemu-ios6.txt` до запуска `launchd` и как минимум трёх демонов
iOS 6; таблица «демон → статус → причина» в `docs/userland/daemons.md`.

### M4. Загрузчик: U-Boot aries → наш booter → XNU — [АГЕНТ], прошивка [ЧЕЛОВЕК]
Решение по умолчанию (D-006): форк `darwin-on-arm/GenericBooter` → `galaxys-booter` (в нашем
репозитории как submodule или каталог `booter/`), board `S5PV210_GALAXYS`.

1. Порт board-слоя GenericBooter: вывод на framebuffer U-Boot (шрифт 8×16) + RAM-лог `0x34F00000`, UART2 putc (на случай джига), таймер-задержка, карта памяти, без инициализации
   дисплея (наследуем U-Boot).
2. Загрузка: GenericBooter собирается как ELF/uImage со встроенными `Mach.img3`, `DeviceTree.img3`,
   `Ramdisk.img3`; U-Boot грузит его `fatload mmc <n> 0x32000000 booter.uimg; bootm 0x32000000`
   (или `go`), позже — запись в `extlinux.conf`.
3. Booter раскладывает Mach-O: сегменты по `vmaddr − 0x80000000 + 0x40000000`; DeviceTree и ramdisk —
   после `topOfKernelData`-резерва (или в bank0, если ядро так умеет — проверить по `arm_vm_init.c`);
   заполняет `boot_args` (см. 0.1): `physBase=0x40000000`, `memSize=0x18000000`, `virtBase=0x80000000`,
   `Video` = framebuffer U-Boot из M0.5-6, `machineType` — своё число (записать в DECISIONS),
   `CommandLine` = `debug=0x16e serial=3 -v rd=md0 symbolicate_panics=1`.
4. Перед прыжком: выключить MMU/D-cache U-Boot, `DSB; ICIALLU; BPIALL; DSB; ISB`, прерывания
   запрещены, режим SVC.
5. **DeviceTree для Galaxy S** (`devicetree/galaxys.xml` или формат `dtc-AppleDeviceTree`):
   `/` (`compatible = "N90AP", "iPhone3,1", "AppleARM"`, `model = "iPhone3,1"`), `/chosen`, `/memory`,
   `/cpus/cpu0`, `/arm-io` с узлами `uart2`, `vic`, `timer`, `sdhci2`, `fimd`, `i2c2`, `gpio`
   (по образцу `RealView.devicetree` и Leo `DeviceTree.leo.bin` — его структуру реконструировать
   по коду, бинарь в репо не класть).
6. Тест без ядра: booter выводит разобранные сегменты и `boot_args` на экран (и в RAM-лог) и останавливается.

Критерий: лог booter'а на телефоне с корректными `boot_args`; затем первый символ из `locore`
(запись в UTXH2 до MMU) — `docs/logs/m4-handoff.txt`.

### M5. Ядро на телефоне: консоль, таймер, прерывания, память — [АГЕНТ]+[ЧЕЛОВЕК] для запусков
1. Ранний `kprintf` → RAM-лог + чекпоинт-полосы на framebuffer до MMU, текстовая консоль после; UART2 — опционально.
2. VIC + PWM-таймер: периодический тик, `kprintf` из IRQ.
3. Инициализация VM: 384 МБ, `pmap`, `kalloc` — тест-аллокации.
4. Загрузка до `bsd_init` → поиск root (ramdisk `rd=md0` с минимальным darwin-on-arm ramdisk).

Критерий: на телефоне ядро доходит до `launchd` из минимального ramdisk (или до понятной паники
после `bsd_init`) — `docs/logs/m5-phone-boot.txt`.

### M6. Дисплей — [АГЕНТ]
1. **Этап A (наследование).** Использовать framebuffer U-Boot: `Boot_Video` + `initialize_screen`
   (как в Leo, без проверок MDP). Текстовая консоль ядра на экране.
2. **Этап B (IOKit).** Сервис по образцу `IOS7LeoDisplay.cpp` (и `IOS7LabDisplay.cpp` как более
   простого): IOMobileFramebuffer-совместимый интерфейс, `IOSurface`, swap/vsync по FIMD VIC2 #1.
   Формат пикселя — тот, что даёт FIMD (ожидаемо XRGB8888 24 бит или RGB565; userland iOS 6 ждёт
   BGRA8888 — проверить и при необходимости перенастроить WINCON0 BPPMODE).
3. **Этап C (свой драйвер FIMD+панели)** — нужен для suspend/resume и независимости от U-Boot:
   SPI-gpio последовательность s6e63m0 из `drivers/gpu/drm/panel/panel-samsung-s6e63m0.c` (mainline
   Linux) и тайминги из mainline (`s6e63m0` 480×800, проверить pixel clock и porch'и там же).
   Питание LDO7/LDO17 — через MAX8998 на i2c-gpio (поначалу оставить как включил U-Boot).
4. Масштаб UI (решается в M9): **HD2 уже решил это для 480×800** — iOS рендерит 320×533 pt @1x
   (`IOS7LeoRenderMode.h`: `LEO_RENDER_WIDTH=320, LEO_RENDER_HEIGHT=533`), ядро масштабирует ×1.5
   (`leo_scanout_copy_row`: 320 BGRA → 480 RGB565). Экран HD2 тоже 480×800 — берём этот режим
   по умолчанию. Запасной вариант — 320×480 pt ×1.5 = 480×720 + поля 40 px.

Критерий: этап A — паника/лог ядра видны на экране; этап B — тестовый клиент рисует через
IOSurface/IOMobileFramebuffer.

### M7. Накопитель microSD и первая загрузка userland на телефоне — [АГЕНТ]
1. Драйвер SDHCI2 (`0xEB200000`, VIC1 #28): стандартный SDHCI 2.0 (Samsung-расширения: регистры
   `CONTROL2/3/4`, выбор клока). Шаблон IOKit-обвязки — `IOS7LeoSDCC2.cpp` / `IOS7LabPL181.cpp`
   (блочное устройство + `IOStorage`), логику контроллера — по mainline `drivers/mmc/host/sdhci-s3c.c`.
2. Сначала PIO, потом ADMA2.
3. Разметка карты: p1 vfat (U-Boot/booter, `extlinux`), p2 HFS+ rootfs 10B329 (готовится
   `tools/make-sdcard.sh` на Linux: `mkfs.hfsplus`, копирование с сохранением прав/флагов).
4. Загрузка с `rd=disk0s2` (имя уточнить), launchd, демоны — как в M3.

Критерий: на телефоне `launchd` iOS 6.1.3 стартует с microSD, лог (экран/RAM-лог) — `docs/logs/m7-userland.txt`.

**Статус (2026-12-19): критерий выполнен.** `GalaxySSDHCI` (PIO, D-013), образ `tools/make-sdcard.sh`
(D-014: p1 FAT32, p2 rootfs, p3 /var, `rd=disk0s2`); на телефоне launchd стартует с microSD, лог —
`docs/logs/m7-userland.txt`. Не сделано: ADMA2, IRQ, проверка целостности записи; падает `syslogd`
(только на телефоне) и `powerd` (как в QEMU). В JOURNAL/D-013/D-014 эта работа ошибочно названа «M6».

### M8. Исследование GPU (параллельно M5–M7, решение до M9) — [АГЕНТ]
1. Из своего IPSW (`local/`) достать kernelcache iPhone3,1 10B329 (расшифровка ключом из The Apple
   Wiki, распаковка LZSS), выделить kext `AppleSGX`/`IMGSGX535` и userland
   `/System/Library/Extensions/IMGSGX535GLDriver.bundle` (из rootfs).
2. Разобрать (Ghidra/IDA): MMIO-регистры, ревизия ядра (`EUR_CR_CORE_REVISION`), загрузка
   микроядра (ukernel), MMU GPU, требования к питанию/клокам, IOKit-интерфейс к userland.
3. Сравнить с SGX540 (vendor-ядро Samsung Galaxy S, драйвер `pvrsrvkm`, DDK 1.5/1.6 —
   найти исходники ядра GT-I9000 Samsung opensource, например линия CyanogenMod `android_kernel_samsung_aries`):
   номер ревизии, адрес `0xF3000000`, клоки G3D, питание (MAX8998 LDO/BUCK).
4. Учесть опыт nano-порта: Apple GLES 1.1 поверх своего `n31_mbx_hw.c` + `AppleMBXDevice.cpp`,
   GLES 2.0 shim (`n31_gles2_mbx.c`) — подход «свой kext под Apple userland-драйвер».
5. Варианты результата (оформить как D-007 **[РЕШЕНИЕ]**):
   (а) «кормить» Apple `IMGSGX535GLDriver` своим kext-ом для SGX540 (если совпадает протокол
   ukernel и ревизии близки); (б) софтверный `OpenGLES.framework` (Mesa softpipe/llvmpipe под
   armv7 Mach-O — очень дорого, медленно); (в) отказ от SpringBoard → тестовый UI на 2D (G2D).
   С оценкой трудоёмкости.

Критерий: `docs/gpu-research.md` с фактами (адреса, ревизии, протокол), рекомендацией и решением.

### M9. Тач, UI и периферия — [АГЕНТ]
1. Тач MXT224: I²C2 (`0xE1A00000`, VIC1 #19), адрес `0x4a`, IRQ GPJ0-5 (falling edge, через
   GPIO-EINT → VIC), reset GPJ1-3. Протокол — mainline `drivers/input/touchscreen/atmel_mxt_ts.c`
   (object table, T9 multitouch). IOKit HID — по образцу `IOS7LeoHIDTouch.cpp`
   (+ `IOS7LeoTouchQueueProtocol.h`). Координаты 480×800 → точки iOS с учётом масштаба M6.4.
2. Кнопки: Power, VolUp/Down, Home (gpio-keys в `s5pv210-galaxys.dts`), тачкеи Cypress.
3. SpringBoard с выбранным путём GPU (M8).
4. Питание/батарея: MAX8998 + MAX17040 → `IOPMPowerSource`. RTC. Акселерометр BMA023 →
   `AppleM68Accelerometer`-подобный HID. Звук WM8994 — позже.
5. USB OTG DWC2 → gadget + USBMux (опыт nano: `n31_usbmux.c`) — для `ssh`/логов по USB.
6. Wi-Fi BCM4329, модем, камеры — вне текущих целей.

Критерий: SpringBoard (или выбранный UI) отображается и реагирует на тач.

---

## 3. Структура репозитория, которую нужно создать

```
AGENTS.md                правила для исполнителя
docs/                    PLAN, DECISIONS, JOURNAL, hw/, logs/, userland/, gpu-research.md
patches/xnu/             патчи к references/xnu-hd2 (git format-patch), применяются по порядку
booter/                  galaxys-booter (форк GenericBooter) или submodule
devicetree/              исходник DeviceTree Galaxy S
tools/                   docker/, build-kernel.sh, build-uboot.sh, apply-patches.sh,
                         extract-rootfs.sh, make-labroot.sh, make-sdcard.sh, hello-uart/
work/   (в .gitignore)   рабочие копии деревьев и сборки
local/  (в .gitignore)   IPSW, ключи, rootfs, kernelcache, бэкапы — только у владельца
```

## 4. Риски

| Риск | Вероятность / влияние | Что делаем |
| --- | --- | --- |
| Не собирается toolchain/ядро (M1) | высокая / блокирующий | Docker trusty + darwin-sdk; запасные пути в M1; тайм-бокс 4 недели |
| GPU: iOS 6 UI без GL не поднимается | высокая / критичный | M8 до UI; варианты (а)/(б)/(в) |
| Кирпич / потеря EFS-IMEI | низкая при правилах / критичный | M0.5 бэкап; шить только KERNEL; SPL не трогать; OneNAND не писать |
| Нет UART-джига (факт) | есть / сильно тормозит M4–M5 | экран-чекпоинты, лог в RAM → SD, ums/fastboot (D-007); джиг — опционально |
| 512 МБ (доступно 464, ядру 384) | средняя / средний | урезание демонов; позже — bank0 как доп. память; LZ4-компрессия как в nano |
| iOS 7-адаптеры ломают iOS 6 | средняя / средний | аудит M2.4, по умолчанию выключены |
| Cortex-A8: нет SDIV/UDIV, VFPv3 | низкая / средний | iOS 6 armv7 под это рассчитан; свой код — `-mcpu=cortex-a8` |
| MobileGestalt/демоны ждут железа iPhone | высокая / средний | DeviceTree N90AP, стабы IOKit-сервисов, урезание демонов |
| Юридическое | — | Apple-файлы только в `local/`, не публикуются |

## 5. Ближайшие задачи (по порядку)

1. ~~M1~~, ~~M3 (критерий)~~, ~~M2 (сборка)~~ — выполнены. **2026-12-19: XNU запущен на телефоне** — U-Boot v4 → booter → ядро до
   «Waiting on root device» (M5 по экрану, JOURNAL). С ramdisk darwin-on-arm (D-012) — **userland до `login:`** на телефоне. M0.5.4 (U-Boot) и M4 (booter) — собраны,
   ждут запуска на телефоне по `docs/hw/uboot.md` (D-011). Далее: M0.5 — сверить U-Boot aries с
   MTD-раскладкой CM7 до любой прошивки; M4 — booter; M3.5 — демоны (`powerd`/IOPM).
2. M0.5.1, M0.5.2, M0.5.4: проверка телефона, бэкап, сборка U-Boot с меню отладки — передать владельцу.
3. M2.4: аудит `QSD8250_LEO`-блоков (можно параллельно с M1, только чтение кода).
4. M0.5.6–M0.5.8: снять состояние FIMD и проверить hello-fb (как только у владельца будет U-Boot).
5. M2.1–M2.3: регистрация таргета, `pe_s5pv210_galaxys.c`, таймер.
