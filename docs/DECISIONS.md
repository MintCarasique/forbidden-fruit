# Журнал решений

## D-001 · 2026-12-19 · целевая ОС: iOS 6.1.3 (10B329), userland iPhone 4

**Решение.** Основной userland — iPhone 4 (iPhone3,1 / N90AP), **iOS 6.1.3 build 10B329**, 32-bit armv7.
Ядро — XNU из линии `xnu-hd2`, адаптированное под S5PV210.

**Почему именно это:**

- iPhone 4 — эталон, на котором `xnu-hd2` уже показал iOS 7 userland на HD2 (твит автора: «iOS 7 for
  iPhone 4 running on HD2»). Значит, iPhone-4-семейство userland и XNU-линия уже совместимы.
- 6.1.3 — последняя и самая отлаженная iOS 6 для iPhone 4; 32-битный armv7, без armv7s и 64-бит.
- iPhone 4 — младший A4-смартфон с 512 МБ RAM: ровно как у i9000. Нагрузка на память сопоставима.
- iOS 6 легче и холоднее iOS 7 (у iPhone 4 iOS 7 славится тормозами), UI классический, а
  совместимых 32-битных приложений для iOS 6 много.
- iPhone 4S/armv7s и всё 64-битное не подходит: Cortex-A8 не умеет armv7s.

**Запасные варианты (не основной):**

- iPhone 3GS, iOS 6.1.6 (10B500) — userland, рассчитанный на 256 МБ и 600 МГц Cortex-A8; легче по
  памяти, но разрешение 320×480 и другой набор ресурсов. Брать, если iPhone 4-й userland не влезет.
- iPhone 4, iOS 7.1.2 (11D257) — ровно то, что уже демонстрировал xnu-hd2; брать, если с 6.1.3
  окажутся несовместимы какие-то ожидания XNU-линии.
- iPhone OS 3.x (iPod touch 2G-стиль) — только как совсем лёгкий отладочный userland, не цель.

**Чего не берём:** iOS 6.0.x (сырее), iOS 7.0.x, любые 64-битные сборки, armv7s (4S), iPad-userland.

**Важно:** Apple не разрешает iOS на не-Apple железе; userland собираем сами из собственного IPSW и
не распространяем. Проект — исследовательский, не для повседневного использования.

## D-002 · 2026-12-19 · база — xnu-hd2, ветка xnu/hd2-source

**Решение.** Стартуем с `Garysss123/xnu-hd2` @ `xnu/hd2-source` (8137aa25, 2026-10-08) и её предка
`HTC-Leo-Revival-Project/xnu`. Ветка `xnu/hd2-genericbooter` (36b5da2a) даёт описание контракта
загрузки (raw Mach-O + DeviceTree handoff), её держим рядом как документацию.

**Что известно по README репозитория (проверять по коду):**

- Это **не** готовый билд-пакет: нужен внешний Darwin/Mach-O ARM toolchain, сгенерированные
  заголовки XNU и совпадающая target-конфигурация.
- Исходники включают HD2-специфичные CPU/interrupt/timer, RAM, SDCC, MDP-дисплей и Type2A-тач,
  IOKit display/HID сервисы. Цель — ARMv7 Thumb.
- Аудит репозитория проверяет только целостность дерева, не сборку и не запуск.

## D-003 · 2026-12-19 · твёрдая цель по железу

- CPU: S5PV210 Cortex-A8, ARMv7-A, NEON/VFPv3. Нет `SDIV/UDIV` (они есть только у ARMv7VE+):
  нельзя использовать целочисленное деление из ARM-режима, чужой код с ним не взлетит.
- UART-консоль: UART2 (`serial@e2900800`), ttySAC2 115200 (mainline `chosen/stdout-path`).
- Прерывания: VIC0–VIC3, PL192 (не GIC, в отличие от более новых ARM).
- Таймеры: PWM-таймеры (`pwm@e2500000`) и System Timer. MCT у S5PV210 нет (он есть только в Exynos4).
- Память (mainline DTS `memory@30000000`, суммарно 464 МБ доступно ядру):
  `0x30000000+0x05000000`, `0x40000000+0x10000000`, `0x50000000+0x08000000`.
- Дисплей: FIMD (`fimd@f8000000`) → параллельный RGB → панель Samsung `s6e63m0`; MIPI-DSI не
  используется. Управление панелью — SPI bit-bang через GPIO (mainline DTS, `s5pv210-aries.dtsi`).
  *Исправлено 2026-12-19: в первой редакции ошибочно было «FIMD + MIPI-DSI».*
- Тач: Atmel MXT224 (`atmel,maxtouch`, I²C-адрес 0x4a, IRQ GPJ0-5).
- Звук: WM8994; PMIC: MAX8998; заряд: MAX17040; акселерометр: BMA023; свет/приближение: GP2AP002.
- Wi-Fi/BT: BCM4329; модем: XMM6160 (Samsung IPC); камеры: CE147 / S5KA3DFX.
- Накопители: OneNAND (контроллер `0xB0600000`; загрузчики, KERNEL, EFS) — не трогаем; встроенная
  moviNAND 8/16 ГБ на sdhci0 (non-removable); microSD на sdhci2 (bus-width 4, CD — GPH3_4,
  питание LDO5); sdhci1 занят BCM4329 Wi-Fi. Для первого этапа rootfs — на microSD.

## D-004 · 2026-12-19 · шаблон board-кода — pe_s5l8930x.c (Apple A4), а не pe_qsd8250_leo.c

**Решение.** Для M2/M3 (UART, VIC, таймер) за основу берём
`references/xnu-hd2/xnu/pexpert/arm/pe_s5l8930x.c` (и `pe_s5l8900x.c` для сравнения). Из HD2-кода
(`pe_qsd8250_leo.c`, `leo_*`, `IOS7Leo*`) берём загрузку/handoff и IOKit-сервисы дисплея, тача,
накопителя.

**Почему:**

- S5L8930X — это Apple A4, SoC самого iPhone 4, и близкий родственник S5PV210 (общая самсунговская
  линия, Cortex-A8).
- UART в A4-коде того же типа, что у S5PV210: регистры `ULCON/UCON/UBRDIV/UFCON/UFSTAT/UTXH/URXH`.
- У A4 — 4 PL192-совместимых VIC, как VIC0–VIC3 у S5PV210.
- Таргет `S5L8930X` уже прописан в `xnu/makedefs/MakeInc.def` (`-arch armv7`).
- QSD8250 (HD2) — Qualcomm с совсем другими UART, контроллером прерываний и таймерами.

**Оговорки:** адреса, номера прерываний и клок-гейты у A4 другие — сверяем с TRM S5PV210 и
mainline DTS. `timer_configure()` в A4-коде — заглушка (`DUMMY`, жёсткие 24 МГц), таймер пишем
сами на PWM/System Timer.

## D-005 · 2026-12-19 · лаборатория в QEMU до железа

**Решение.** Перед работой на телефоне воспроизводим сборку и загрузку в QEMU `realview-pb-a8`
(таргет `ARMPBA8`), а затем гоняем там iOS 6.1.3 userland (M1, M3).

**Почему:** в xnu-hd2 уже есть лабораторные драйверы `IOS7Lab*` (PL111 дисплей, PL181 SD, PS/2,
HID) — HD2-автор отлаживал userland в QEMU. darwin-on-arm документирует ровно этот путь
(`make TARGET_CONFIGS="debug arm armpba8"`, GenericBooter, QEMU). Так проблемы toolchain/userland
отделяются от проблем железа, и работа идёт без телефона и UART.

## D-006 · 2026-12-19 · цепочка загрузки: U-Boot aries → galaxys-booter → XNU

**Решение.** На телефоне стоят стоковые IBL/PBL/SBL; вместо ядра Android в раздел KERNEL шьётся
U-Boot aries (`xc-racer99/u-boot-aries`, `v2018.09-aries`, `s5p_aries_defconfig`). Он грузит с
microSD наш booter — форк `darwin-on-arm/GenericBooter` с board `S5PV210_GALAXYS`, который раскладывает
Mach-O ядро, DeviceTree и ramdisk (Image3) и передаёт управление с `boot_args` в `r0`.

**Почему:** U-Boot aries уже умеет microSD/extlinux и инициализирует дисплей (`vidconsole`) —
framebuffer можно унаследовать, как HD2 наследует MDP. GenericBooter уже умеет Image3/DeviceTree/
`boot_args`. Прямой raw-Mach-O-handoff (как `xnu/hd2-genericbooter`) возможен позже.

**Память:** XNU получает одну непрерывную область `0x40000000`+384 МБ (`physBase/memSize`);
bank0 `0x30000000`+80 МБ — под framebuffer, booter, DeviceTree, ramdisk.

## D-007 · 2026-12-19 · отладка без UART-джига

**Факт.** У владельца нет UART-джига (телефон куплен на барахолке).

**Решение.** Основные каналы отладки: (1) экран — framebuffer, который оставляет U-Boot aries:
чекпоинт-полосы и текстовая консоль ядра, владелец фотографирует; (2) текстовый лог в RAM bank0
(`0x37F00000`, 1 МБ), после сброса выгружается пунктом меню U-Boot на microSD (`fatwrite`);
(3) USB mass storage / fastboot в U-Boot для обмена файлами без извлечения карты. Все действия в
U-Boot — пункты меню нашей сборки (клавиатурного ввода нет). UART2 в коде оставляем как опциональный
вывод. Джиг — желателен, но не обязателен.

## D-008 · 2026-12-19 · iOS 6 userland на ядре xnu-hd2: ABI, раскладка, сжатие, диск

**Решение.**
1. Userland iOS 6 запускается с `ios7lab_vmabi=1` (64-битные «проводные» структуры вызовов
   `mach_vm_*`, shared region, kernelrpc — общие для iOS 6 и iOS 7) **плюс** новый boot-arg
   `galaxys_ios6=1` (патч 0009): раскладка Apple iOS 6 — dyld `0x2fe00000`, стек ниже,
   shared region `0x30000000–0x40000000`. Раскладка iOS 7 (`0x2c000000`) пересекается с dyld iOS 6.
2. Commpage дублируется read-only по `0xffff1000` (патч 0006) — адрес, который читает iOS 6 dyld/Libc.
3. HFS+-сжатие (decmpfs типы 3/4, zlib) поддерживается **встроенно в ядро** (патч 0005, своя
   реализация) вместо Apple-kext `AppleFSCompressionTypeZlib`. Нужно и в QEMU, и на телефоне.
4. Rootfs не правится: SD-образ с MBR, `disk0s1` = оригинальный rootfs, `disk0s2` = `/private/var`
   (как в стоковом `fstab`). Сборка — `tools/make-labroot.sh`.

**Почему:** минимум отличий от оригинала — всё, что отличает iOS 6 от iOS 7-лаборатории HD2,
собрано в явные патчи с понятной причиной; пользовательские файлы Apple не модифицируются.

## D-009 · 2026-12-19 · ошибки ядра, найденные долгим прогоном iOS 6

**Решение.**
1. Возврат после `bkpt` в ядре (патч 0010): обработчик prefetch abort, если на `pc` стоит
   `bkpt` и KDP активен, отдаёт его KDP и продолжает со следующей инструкции; выход —
   через `return_to_kernel` (как у data abort). Без этого `stack_snapshot` (его вызывает
   `ReportCrash`) зацикливался, и второй вход в KDP ждал внешнего отладчика вечно.
2. `wired_count` в pmap **ограничивается нулём** вместо assert/panic (патч 0011). Настоящая
   причина — признак WIRED хранится на физической странице, а счётчик ведётся отдельно для
   каждого pmap; правильное исправление — признак wired на каждом отображении (программный
   бит PTE). Отложено: счётчик — только статистика, а переписывание pmap лучше делать в M2
   на целевом SoC.
3. В лабораторных прогонах `debug=0x8` (без ожидания отладчика при старте) и автоостановка
   QEMU по регулярному выражению (`STOP_RE`/`STOP_DELAY` в `tools/run-lab-qemu.sh`).

**Почему:** обе ошибки есть и в исходном xnu-hd2 и проявятся на телефоне; 0010 — правильное
исправление, 0011 — осознанный обход с записанной причиной.

## D-010 · 2026-12-19 · таргет S5PV210_GALAXYS наследует путь ARMPBA8

**Решение.**
1. Новый machine config `S5PV210_GALAXYS` (патч 0012). Сборка дополнительно определяет
   `BOARD_CONFIG_ARMPBA8=1`: ~150 блоков ARMPBA8 вне кода RealView — это ABI-адаптеры iOS и
   трассировка, на которых userland iOS 6 проверен в QEMU (M3). Железо RealView
   (`pe_realview.c`, драйверы `IOS7Lab*`, их регистрация) исключено `!BOARD_CONFIG_S5PV210_GALAXYS`.
   Аудит — `docs/ios7-compat-audit.md`.
2. Платформа (патч 0013, исходники в `work/galaxys/`): консоль UART2 с настройками U-Boot
   (без перепрограммирования делителя), VIC0–3 в невекторном режиме, timebase — PWM3
   (32-бит, расширение до 64 как у Leo), тик 1 кГц — PWM4 (VIC0 #25), частота — из регистров
   тактирования (переопределение `galaxys_pclk_hz=`), экран — буфер U-Boot из `boot_args.Video`,
   перезагрузка — SWRESET. Вывод kprintf на экран — `-galaxys-kprintf-fb` (нет UART-джига, D-007).
3. Барьеры `isb` после CSSELR/CPACR, как у Leo (патч 0014).

**Почему:** меньше всего правок и единственный путь, проверенный на userland iOS 6;
отдельный макрос вместо ARMPBA8 потребовал бы ~150 правок поверх патчей 0006–0011.
**Цена:** имя ARMPBA8 в общих файлах значит «ABI iOS-лаборатории», а не «RealView».

## D-011 · 2026-12-19 · безопасный U-Boot, разметка bank0, booter на GenericBooter

**Решение.**
1. U-Boot: `xc-racer99/u-boot-aries` @`8a1e975f` (v2018.09-aries) с нашим фрагментом
   `tools/uboot/galaxys-xnu.config` и патчами меню/env. Env только в RAM, команд OneNAND/UBI/
   mtdparts/fastboot/DFU нет; меню из 5 пунктов (XNU boot, XNU probe, Dump RAM log, UMS, Reboot).
   Причина: стоковая сборка рассчитана на UBI поверх `0x2380000–0x1EB00000` — у CM7 galaxysmtd там
   system…**EFS** (`0x1D880000–0x1E500000`)…radio, а её пункт по умолчанию через 20 с делает
   `ubi part ubi`; env пишется в OneNAND (`0x1940000`); есть «Update SPL». U-Boot шьётся только в
   KERNEL (`0x1200000`, слот 0xC0000 из 0x780000).
2. Bank0 (`0x30000000–0x34FFFFFF`) — наш, XNU его не видит: booter `0x32000000` (с образами не больше
   32 МиБ), framebuffer `0x34000000` (2 МиБ), heap booter'а `0x34200000` (12 МиБ), RAM-лог
   `0x34F00000` (1 МиБ, magic `GSLG`). Адрес `0x37F00000` из PLAN ошибочен (вне bank0, 80 МиБ).
   XNU: `0x40000000`, 384 МиБ.
3. Экран: booter читает окно 0 из FIMD (WINCON0/VIDTCON2/VIDW00ADD*), копирует картинку U-Boot в
   свой буфер в bank0 (565 → 32 bpp) и перенастраивает окно на него; иначе буфер U-Boot (он
   релоцирует себя и fb к верху RAM, `0x4C…`) оказался бы внутри памяти ядра. Если состояние FIMD
   не узнано — экран не трогаем, работает только RAM-лог.
4. Booter: GenericBooter @`b2f0298c` + плата `BOARD_SAMSUNG_GALAXYS` (`booter/`, накладывается
   `booter/apply_galaxys.py` при сборке; эталон не меняется). Сырой бинарь для `go`, без ATAG;
   при входе — clean+invalidate D-cache по set/way, MMU/кэши/BP выключены. DeviceTree —
   `booter/devicetree/galaxys.dtsi` (compatible `AppleARM` для AppleARMPE; узлы S5PV210).
   `machineType = 0x5210`. Есть dry-run сборка (стоп перед прыжком) — первый запуск на телефоне.

**Цена:** ramdisk iOS (24 МиБ) + ядро не влезают в 32 МиБ при загрузке на `0x32000000` — для
userland понадобится загрузка ramdisk отдельным файлом или корень на microSD (M6).

## D-012 · 2026-12-19 · booter грузится на 0x30800000 (место под ramdisk)

**Решение.** U-Boot (v5) грузит `galaxys/booter.bin` на `0x30800000` и делает `go` туда же; booter
слинкован с этим адресом. Образ booter'а с ядром и ramdisk — до `0x34000000` (56 МиБ, проверяется
сборкой); framebuffer `0x34000000`, heap `0x34200000`, RAM-лог `0x34F00000` — без изменений (D-011).
Первый корень — ramdisk darwin-on-arm (24 МиБ, HFS+, открытый userland Darwin; в QEMU с ядром
xnu-hd2 доходит до launchd), командная строка `rd=md0 -v debug=0x8 serial=3 -galaxys-kprintf-fb`
(`RAMDISK=darwin tools/build-booter.sh`).
**Почему:** ядро 8,6 МиБ + ramdisk 24 МиБ не влезают в 32 МиБ от `0x32000000`. Низ bank0 после
релокации U-Boot (он уходит к верху RAM, `0x4C…`) свободен.
**Цена:** ещё одна перепрошивка KERNEL. iOS-ramdisk/rootfs по-прежнему не влезет — это M6 (SDHCI).

## D-013 · 2026-12-19 · драйвер microSD: SDHCI2, PIO, сначала только чтение

**Решение.** `GalaxySSDHCI` (`work/galaxys/GalaxySSDHCI.cpp`, патч 0015) — IOBlockStorageDevice по
образцу `IOS7LabPL181` (те же IOStorage-персоналии: IOBlockStorageDriver, IOFDiskPartitionScheme
(MBR), IOMediaBSDClient). Контроллер SDHCI2 `0xEB200000` (microSD на aries), стандарт SDHCI 2.0.
PIO с опросом, без DMA и прерываний; питание/пины/источник частоты — от U-Boot; карта заново
идентифицируется с CMD0 на SDCLK = base/256, передачи — на делителе U-Boot (/2, если U-Boot держал
high-speed); 4-бит; CMD18/CMD25 до 64 блоков. Запись — только с `galaxys_sd_rw=1`; `galaxys_sd=0`
выключает драйвер. Сборка без новых строк в `files.arm`: файл включается в конец `IOS7LabPL181.cpp`,
регистрация — из `AppleARMPE::start` (оба через патч 0012).
**Почему:** минимум нового кода и проверенный в M3 путь IOKit→IOMedia→корень HFS; PIO/опрос
не требуют IRQ SDHCI и DMA, которые ещё не проверены на железе.
**Цена:** медленно (PIO), карта видна как несъёмная; card-detect GPH3(4) только печатается.
Раскладка карты для iOS: p1 FAT32 (U-Boot, booter), p2 HFS+ корень, p3 HFS+ /var → `rd=disk0s2`.

## D-014 · 2026-12-19 · microSD для iOS: FAT32 + два HFS+, правленый fstab, запись только в HFS+

**Решение.** Образ карты собирает `tools/make-sdcard.sh`: p1 FAT32 256 МиБ (`galaxys/booter.bin`,
`galaxys/booter-ramdisk.bin`), p2 rootfs iOS 6.1.3, p3 `/private/var` (из `make-labroot.sh`).
U-Boot читает booter только с `mmc 0:1`, поэтому FAT32 — раздел 1, а корень сдвигается на `disk0s2`.
Единственная правка rootfs — `/private/etc/fstab` (`disk0s2 /`, `disk0s3 /private/var`). Файл в rootfs
сжат, поэтому меняется через `hdutil grow` (+32 МиБ), `hfsplus rm/add/chmod`, плюс копия запасного
заголовка тома, которую `grow` не пишет; fsck_hfs (Linux) — «appears to be OK».
Booter: `rd=disk0s2 galaxys_sd_rw=1 … galaxys_ios6=1`. Драйвер пишет **только внутрь MBR-разделов типа
0xAF**: FAT32 с booter'ом защищён от ошибок записи.
**Почему:** не перешивать U-Boot ради другого номера раздела; правка одного файла rootfs меньше, чем
вложенные таблицы или виртуальный диск в драйвере.
**Цена:** rootfs уже не байт-в-байт стоковый; при поломке HFS+ образ записывается на карту заново.

## D-015 · 2026-12-19 · экран для iOS (M6 этап B): лабораторный IOMobileFramebuffer + масштаб 3/4 на панель

**Решение.** На телефоне включается тот же `IOS7LabDisplay.cpp` (AppleCLCD/IOMobileFramebuffer +
IOSurfaceRoot), что работает в QEMU, через адаптер `work/galaxys/GalaxySLabDisplay.h` (патчи 0012,
0015). iOS по-прежнему получает родной экран iPhone 4 — 640×960 BGRA. Слоты поверхностей и основная
поверхность лежат в одном физически непрерывном кэшируемом пуле (9 × 0x301000 ≈ 27 МиБ,
`IOBufferMemoryDescriptor` при регистрации), а не по фиксированным адресам QEMU. «Показ» кадра
(`ios7lab_realview_present_framebuffer` в `pe_s5pv210_galaxys.c`) копирует поверхность с масштабом 3/4
(ближайший пиксель) в буфер FIMD: 480×720 по центру, поля по 40 px; vblank — сразу после копии.
После первого кадра текстовая консоль ядра перестаёт рисовать (паники рисуют), RAM-лог пишет всё.
**Почему:** userland iOS 6 для n90 рассчитан на 640×960; лабораторный драйвер уже проверен с
backboardd в QEMU. Пул в обычной памяти: память вне XNU отображалась бы strongly-ordered
(невыровненные обращения рендерера → alignment fault); Cortex-A8 кэширует по физическим адресам,
поэтому запись пользователя и чтение ядром когерентны.
**Цена:** копия ~1,4 МиБ на кадр силами CPU; качество масштаба — ближайший пиксель; сенсора нет.
Этап C (свой драйвер FIMD/панели) — позже.

## D-016 · 2026-12-19 · ядро телефона: сбои процессов не роняют систему; свойства питания iPhone

**Решение.**
1. Alignment fault из режима пользователя → `EXC_BAD_ACCESS`/`EXC_ARM_DA_ALIGN` процессу, а не
   паника; `bkpt` из `Debugger()` во время фатального abort перешагивается (патч 0017).
2. «Грязная» страница объекта общего кэша (slide object) при нехватке памяти не отправляется на
   запись в файл кэша, а остаётся в памяти (возвращается в активную очередь, патч 0018). Первый
   вариант — выбрасывать её как чистую — на телефоне ломал процессы (syslogd/notifyd прыгали на 0
   сразу после выброса), поэтому отменён. Откуда бит «изменена» (ложный бит pmap или настоящая
   запись в объект файла) — не выяснено.
3. Платформенный драйвер телефона публикует на IOPMrootDomain пустой
   `SystemPowerProfileOverrideDict`, как это делает платформа iPhone (0012): без него
   `IOPMCopyPowerProfiles` в powerd идёт запасным путём и падает в CoreFoundation.
4. `ERESTART` из BSD-вызова — повтор вызова (pc назад на `svc`), а не паника (патч 0019).

**Почему:** все три — места, где ядро xnu-hd2 расходится с поведением iOS-ядра, проявившиеся только
на телефоне (реальная нехватка памяти, реальные сбои процессов) или по отсутствию драйверов iPhone.
Все правки только под `BOARD_CONFIG_S5PV210_GALAXYS`; лабораторное ядро QEMU не меняется.

## D-017 · 2026-12-20 · правки для userland iOS 6 — общие для телефона и QEMU; минимальный AMFI

**Решение.**
1. Патчи, которые чинят поведение iOS 6 userland (0012: разбор XML createOffscreen и
   `SystemPowerProfileOverrideDict`; 0016–0021, 0024), включены под `BOARD_CONFIG_ARMPBA8`, т. е.
   и в лабораторном ядре QEMU, и на телефоне (ядро телефона определяет `BOARD_CONFIG_ARMPBA8`
   по D-010). Аппаратный код телефона остаётся под `BOARD_CONFIG_S5PV210_GALAXYS`. Пункт D-016
   «лабораторное ядро не меняется» этим отменён: сбой SpringBoard надо воспроизводить в QEMU
   тем же ядром, иначе отладка идёт только через прогоны на телефоне.
2. Лабораторный DeviceTree (RealView) представляется как N90AP/iPhone3,1 (корневой
   `compatible`/`model`/`target-type`, как в `booter/devicetree/galaxys.dtsi`); `LAB_N90AP=0`
   возвращает исходный вид.
3. В ядро добавлен минимальный сервис `AppleMobileFileIntegrity` (патч 0025,
   `work/galaxys/GalaxySAMFI.cpp`): только выдача entitlements процесса из уже загруженной
   ядром подписи (selector 0 — pid, selector 1 — audit token), без проверки подписи и без
   политики. iOS 6 Security.framework читает entitlements только так (не через csops); без
   сервиса backboardd отказывает SpringBoard в check-in (`com.apple.backboard.client`), и
   launchd останавливает SpringBoard.

**Почему:** причина остановки SpringBoard найдена в QEMU по syslog (JOURNAL 2026-12-20). Настоящий
AMFI — закрытый kext Apple; повторяем только видимый userland интерфейс.

## D-018 · 2026-12-20 · календарь не раньше даты сборки ядра

**Решение.** Пока нет драйвера RTC (ни PL031 в QEMU, ни RTC S5PV210 на телефоне),
`AppleARMPE::getGMTTimeOfDay` возвращает дату сборки ядра (по `__DATE__`) или
`galaxys_time=<unix-секунды>`, если она позже (патч 0028).

**Почему:** с часами на 1970 installd на каждой загрузке считает `/Applications` (2013) новее
своего кэша и перестраивает его; при регистрации приложений в LaunchServices он синхронно ждёт lsd,
а lsd, запущенный этим же сообщением, ждёт installd («Seeding database») — SpringBoard ждёт обоих,
картинки нет. Со временем ≥ 2013 кэш, сохранённый на прошлой загрузке, считается свежим.
Ограничение: на самой первой загрузке (кэша ещё нет) блокировка остаётся — нужна вторая загрузка.
Настоящий RTC — отдельная задача.

## D-019 · 2026-12-20 · workqueue: добавлять поток, если все потоки уровня заблокированы

**Решение.** В `workqueue_add_timer` (bsd/kern/pthread_synch.c) при отсутствии активных потоков
на уровне приоритета новый поток добавляется сразу, даже если какой-то поток заблокировался меньше
200 мкс назад (патч 0029). **Почему:** у installd запрос lsd ждал третьего рабочего потока;
таймер отказался его создавать по этой эвристике и после перевзвода не сработал (причина
несрабатывания не найдена). Отказ от эвристики только чуть увеличивает число потоков.

## D-020 · 2026-12-20 · MACH_PORT_TEMPOWNER: принимать без importance donation

**Решение.** `mach_port_set_attributes` под ARMPBA8 принимает flavor 4 (TEMPOWNER) и 5
(IMPORTANCE_RECEIVER) для валидного receive-права и возвращает `KERN_SUCCESS`, ничего не делая
(патч 0031). **Почему:** libxpc iOS 6 (xnu-2107) ставит TEMPOWNER на порт каждого нового соединения;
отказ ядра xnu-2050 ломал все XPC-соединения (lsd → installd, SpringBoard «Connection invalid»).
Importance donation в этом ядре нет, приоритеты не наследуются — для порта это допустимо.
