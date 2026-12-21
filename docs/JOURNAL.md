# Журнал

## 2026-12-19 — этап 0

- Выбран путь 2: собственный XNU/iOS-порт на GT-I9000.
- Целевая ОС: **iOS 6.1.3 build 10B329, iPhone 4 (iPhone3,1 / N90AP), armv7**. См. D-001.
- Заведены: `README.md`, `docs/PLAN.md`, `docs/DECISIONS.md`, `docs/JOURNAL.md`.
- Склонён эталон: `references/xnu-hd2` → `xnu/hd2-source` @ 8137aa25 (2026-10-08), просмотрена
  ветка `xnu/hd2-genericbooter` @ 36b5da2a (есть `BOOT-HANDOFF.md`).
- Скачаны mainline DTS: `references/linux-s5pv210/{s5pv210-galaxys.dts,s5pv210-aries.dtsi,s5pv210.dtsi}`.
  Из них подтверждены: UART2 `0xe2900800`, stdout-path uart2; VIC-прерывания; память суммарно 464 МБ;
  панель `s6e63m0`; тач `atmel,maxtouch` 0x4a; microSD — sdhci2 (CD GPH3_4); Wi-Fi — sdhci1.
- Осмотрены `README.md` и `SOURCE-AUDIT.md` xnu-hd2: репозиторий — source-only; сборке нужны
  внешний Darwin/Mach-O ARM toolchain, сгенерированные заголовки и target-конфигурация;
  аудит не подтверждает сборку/запуск.
- Прочитаны `README.md` iOS-on-iPod-nano и `xnu-hd2`: nano-порт использует XNU-линию от xnu-hd2,
  iOS 4-эры ядро, LZ4-компрессию, переиспользует MBX Lite драйвер; HD2-порт запускал iOS 7
  iPhone-4 userland (по твиту автора).

**Дальше:** разобрать `pe_qsd8250_leo.c` / board-файлы; найти или собрать toolchain и target config
для воспроизводимой сборки HD2-ядра.

## 2026-12-19 — ревизия плана

- В `xnu-hd2` найден `pe_s5l8930x.c` (Apple A4): тот же самсунговский UART и 4 PL192 VIC, что у
  S5PV210. Принят шаблоном для M2/M3 — D-004.
- Исправлены ошибки: дисплей — FIMD → параллельный RGB + SPI-управление панелью (не MIPI-DSI);
  у S5PV210 нет MCT (PWM-таймеры + System Timer); пересчитано масштабирование UI в M7
  (320×480 pt × 1.5 = 480×720 px на 480×800).
- В план добавлены M1.5 (передача управления U-Boot → XNU) и M5.5 (исследование GPU:
  SGX540 vs SGX535 iPhone 4) — GPU поднят до главного риска. В M1 — запасной путь по toolchain.
- Корень проекта заведён под git; `references/xnu-hd2/` и Apple-файлы исключены через `.gitignore`.

## 2026-12-19 — подробный план для исполнителя

- Изучено дерево xnu-hd2: версия Darwin 13.0.0 (линия iOS 6); контракт входа (`boot_args` в r0,
  одна непрерывная RAM, `deviceTreeP` — VA); в `locore.s` зашит UART `0x7f600000`; Leo требует
  128-байтный handoff в `/chosen` (не копируем); 54 файла с `QSD8250_LEO`; есть лабораторный таргет
  ARMPBA8 с драйверами `IOS7Lab*`.
- Найден задокументированный путь сборки (вики darwin-on-arm: Linux, darwin-sdk, clang-3.4, QEMU
  realview-pb-a8, GenericBooter, image3maker, dtc-AppleDeviceTree).
- U-Boot aries: `s5p_aries_defconfig`, шьётся в KERNEL, грузит с SD, поднимает дисплей.
- Сняты адреса и прерывания блоков S5PV210 из mainline DTS (таблица в PLAN 0.4).
- PLAN.md переписан как ТЗ: вехи M0.5–M9, критерии, [ЧЕЛОВЕК]/[РЕШЕНИЕ]; добавлены AGENTS.md,
  D-005 (QEMU-лаборатория), D-006 (цепочка загрузки). Исправлено описание накопителей (OneNAND vs moviNAND).

## 2026-12-19 — M1: toolchain, сборка ядра, загрузка в QEMU

- Владелец: UART-джига нет → план переделан под отладку через экран, RAM-лог → microSD,
  USB mass storage/fastboot в U-Boot (D-007, PLAN M0.5).
- Окружение: WSL2 Ubuntu 24.04 + Docker внутри WSL; образ `galaxys-darwin-toolchain`
  (Ubuntu 14.04, clang-3.4, darwin-sdk/cctools 895). Грабли и решения — `docs/build.md`.
- Эталон darwin-on-arm/xnu `armpba8` собран → `Mach-O armv7 executable`.
- xnu-hd2: экспорт неполный для сборки — CRLF (Windows-клон), потерянные биты исполнения, нет
  Makefile `IOKit/storage`, `#`-уведомления в C/yacc, барьер nokextd только для LEO, 5 include по
  голому имени, HD2-файлы не в `files.arm`, нет `leo_scanout_row.c` и 5 диагностических функций.
  Всё закрыто 5 патчами (`patches/`), исходник `references/` не менялся.
- Собрано: `hd2 armpba8`, `hd2 qsd8250_leo` (HD2-код компилируется и линкуется нашим toolchain'ом;
  ядро LEO не запускалось и не будет — у нас другой SoC).
- **QEMU realview-pb-a8: ядро xnu-hd2 (ARMPBA8) загружается до userland darwin-on-arm ramdisk** —
  Darwin 13.0.0, `BSD root: md0`, `launchd[1] has started up`, fsck_hfs, getty
  (`docs/logs/m1-qemu-armpba8.txt`). Приглашения `login:` на серийной консоли нет (getty на
  другом tty) — не важно для дальнейшего.
- Находка: HD2 рендерит iOS в режиме 320×533 pt и масштабирует ×1.5 → 480×800 — режим для нас.

**Дальше:** M2.4 — аудит `QSD8250_LEO`-блоков (iOS 7-адаптеры vs iOS 6); M3 — нужен IPSW
`iPhone3,1_6.1.3_10B329_Restore.ipsw` от владельца (в `local/ipsw/`); M0.5 — проверка телефона.

## 2026-12-19 — M3 начало: rootfs iOS 6.1.3; телефон

- Владелец: телефон — GT-I9000 с **CyanogenMod 7.2** (root есть), microSD пока не вставлена; IPSW
  `iPhone3,1_6.1.3_10B329_Restore.ipsw` положен в `local/ipsw/`, SHA1 `f8c53328…eb23` совпал с
  официальным (api.ipsw.me, URL secure-appldnld.apple.com).
- Ключи 10B329 iPhone3,1 (кодовое имя **BrightonMaps**, не Innsbruck) — The Apple Wiki,
  сохранены в `local/keys/` (не в git).
- Образ `galaxys-ipsw-tools` (xpwn: dmg, xpwntool, hfsplus) — `tools/build-ipsw-image.sh`.
- `tools/extract-rootfs.sh`: rootfs → HFS+ 1.27 ГБ (iOS 6.1.3 10B329, dyld_shared_cache_armv7,
  165 LaunchDaemons, `IMGSGX535GLDriver.bundle`), DeviceTree N90AP (Apple flat DT), restore ramdisk,
  kernelcache → `Mach-O armv7` (свой распаковщик `tools/img3_lzss.py`; поток короче на 35 байт и
  adler32 не сходится — вероятно, незашифрованный хвост img3 портится при расшифровке; для анализа
  kext'ов несущественно, но помнить). Всё в `/root/galaxys-work/apple/10B329-n90` (WSL, вне git).
- `docs/hw/backup.md`: бэкап EFS по adb (только чтение) — ждёт подключения телефона.

**Дальше:** M3.3–M3.4 — lab-rootfs на PL181 (SD в QEMU) и загрузка iOS 6 `launchd` с ядром ARMPBA8;
бэкап EFS, когда владелец подключит телефон.

## 2026-12-19 — бэкап EFS, разведка телефона

- Подключение по adb: `CyanogenMod-7.2.0-galaxysmtd`, ядро 2.6.35.14,
  `console=ttySAC2,115200`. adb shell — сразу root.
- **Раскладка MTD** (не BML): OneNAND mtd0 boot 7.5 МБ, mtd1 recovery, mtd2 system, mtd3 cache,
  mtd4 efs 12.8 МБ, mtd5 radio, mtd6 datadata, mtd7 reservoir; moviNAND 8 ГБ (`mmcblk0`: p1 5.9 ГБ
  «sdcard», p2 1.9 ГБ /data). Видимая Linux RAM ≈ 338 МБ. Внешней microSD нет.
- Бэкап (только чтение): `tar /efs`, `tar /radio`, плюс zip CM 7.2 и радио JVT с телефона →
  `local/backup/`, хеши — `docs/hw/backup-hashes.txt`, md5 `nv_data.bin` сверен с телефоном.
  Сырые образы MTD не снялись (I/O error, nanddump без ограничения — остановлен, файл удалён).
- **Важно для M0.5:** U-Boot aries и `heimdall --KERNEL` нужно сверить с MTD-раскладкой CM7
  (PIT/разметка после перехода на MTD). Владельцу ничего не шить до этой проверки.

**Дальше:** M3.3–M3.4 — iOS 6 rootfs в QEMU.

## 2026-12-19 — M3: launchd iOS 6.1.3 стартует в QEMU

**Результат (запущено в QEMU, не на телефоне):** ядро xnu-hd2 ARMPBA8 монтирует оригинальный rootfs
10B329 с эмулированной SD (PL181), `launchd[1] has started up`, fsck обоих разделов, mount `/` и
`/private/var`, затем launchd запускает 47 процессов — configd, syslogd, lockdownd, mediaserverd,
powerd, keybagd, locationd, wifid, BTServer, mDNSResponder, … последним `backboardd`.
Лог — `docs/logs/m3-qemu-ios6.txt`, таблица — `docs/userland/daemons.md`, решения — D-008.

Путь (каждый шаг — наблюдаемая ошибка → причина → исправление):
1. SD-образ: MBR, disk0s1 = rootfs как есть, disk0s2 = `/private/var` (`tools/make-labroot.sh`).
   xpwn падал на сжатых файлах и терял владельцев → `tools/hfs_tree_tar.py` + `hdutil untar`,
   патч xpwn `readlink`. Два 10/8-байтных сжатых файла в var (`.forward`, `SweepStore`) — пустые.
2. Драйвер PL181 из HD2 включается `ios7lab_sdroot=1`; `rd=disk0s1` — root смонтирован.
3. `exec /sbin/launchd errno 45`: decmpfs тип 4 не зарегистрирован → **патч 0005**, своя
   реализация zlib-декомпрессоров типов 3/4 в ядре.
4. dyld: data abort `0xffff1020` → iOS 6 commpage по `0xffff1000` → **патч 0006** (алиас).
5. dyld: `dyld_fatal_error` → **патч 0007** печатает сообщение: «throwf, out of memory» (ABI
   `mach_vm_allocate`) → `ios7lab_vmabi=1`; затем «Library not loaded: libbsm» — общий кэш не
   принят.
6. **Патч 0008** (трассировка) показал: map OK, slide EFAULT; ни одна страница региона не читается,
   `vm_fault=KERN_INVALID_ADDRESS` — регион не вошёл в карту задачи: раскладка iOS 7
   (`0x2c000000`) пересекается с dyld iOS 6 (`0x2fe00000`) → **патч 0009**, boot-arg
   `galaxys_ios6=1`. После этого slide OK и userland пошёл.

Ядро: sha256 `dca2fe9b…8280` (`docs/logs/m1-kernels.sha256`).

**Не проверено:** что демоны делают после exec (часть, вероятно, падает/ждёт железо); вывод
лога остановился на старте `backboardd` — идёт 10-минутный прогон. Патчи 0007/0008 —
лабораторная диагностика, на телефон не идут (или под флагом).

**Дальше:** разбор длинного прогона и `backboardd`; M2 (таргет S5PV210_GALAXYS).

**Дополнение (600-секундный прогон):** запущен **SpringBoard** (exec OK), всего 61 запуск
процессов; `powerd` падает на неопределённой инструкции в общем кэше, `mediaserverd` — запрет
исполнения данных; через ~8 минут паника ядра без текста в логе
(`docs/logs/m3-qemu-ios6-long.txt`, разбор — `docs/userland/daemons.md`).

## 2026-12-19 — разбор паники и `powerd` (D-009)

**Сделано.** Лабораторные прогоны с `debug=0x8`; патч 0007 дополнен стеком пользовательского
потока и дампом prefetch abort ядра.
- Паника без текста = зависание в KDP: `ReportCrash` → `stack_snapshot` → `bkpt`, возврат на тот
  же `bkpt`. **Патч 0010**: продолжать после `bkpt`; по пути исправлены сбитый `__abort_count`
  (давал «recursive abort») и возврат из prefetch abort ядра (портил SVC `sp` → stack protector).
- Следом — assert `wired_count >= 1` в pmap (`launchd`) → **патч 0011** (ограничение нулём,
  обход; настоящая причина записана в D-009).
- `powerd`: намеренная ловушка CF в `_CFBasicHashAddValue` из `IOPMCopyPowerProfiles` — ответ
  IOPM отличается от iPhone; ядро тут ни при чём.
- `tools/run-lab-qemu.sh`: автоостановка по `STOP_RE`/`STOP_DELAY`.

**Проверено (запущено в QEMU):** ~17 минут без паники, 82 запуска процессов, снимок стеков
обработан (`docs/logs/m3-qemu-ios6-stable.txt`). Хеш ядра — `docs/logs/m1-kernels.sha256`.

**Не работает:** `powerd` (в цикле), `mediaserverd`, `mDNSResponder`, `imagent`.

**Дальше:** тестовая служба для быстрой проверки `stack_snapshot`; свойства IOPM для `powerd`;
M2 (таргет S5PV210_GALAXYS).

## 2026-12-19 — M2: таргет S5PV210_GALAXYS собирается

**Сделано.** Патчи 0012 (регистрация таргета, наследование ARMPBA8, исключение RealView,
identity-map UART `0xE2900000` в locore), 0013 (`pe_s5pv210_galaxys.c/.h`,
`galaxys_s5pv210_timer.c` — исходники в `work/galaxys/`), 0014 (`isb` для реального A8).
`tools/mkpatch.py` умеет новые файлы. Аудит платформенных блоков — `docs/ios7-compat-audit.md`, D-010.

**Проверено (собрано, не запущено):** `build-kernel.sh hd2 debug s5pv210_galaxys` →
`mach_kernel` Mach-O armv7, `__TEXT` vmaddr `0x80001000`, символов RealView нет, `GalaxyS_*` есть;
sha256 `ec78888f…abada` (`docs/logs/m1-kernels.sha256`). Сборка ARMPBA8 с патчами 0001–0014
проходит; для ARMPBA8 изменения только в условиях препроцессора, QEMU-прогон не повторялся.

**Не проверено:** всё, что касается железа — регистры PWM/VIC/UART/тактирования сверены с Linux
DTS и памятью о TRM, не с самим TRM (помечено «TRM» в `pe_s5pv210_galaxys.h`). Запуск — только
на телефоне (M4/M5).

**Дальше:** M0.5 — сборка U-Boot aries и сверка с MTD CM7; M4 — booter (boot_args: physBase
`0x40000000`, memSize 384 МиБ, Video из FIMD U-Boot, обнулённый TTB, boot-args
`ios7lab_vmabi=1 galaxys_ios6=1 -v -galaxys-kprintf-fb`).

## 2026-12-19 — M0.5: U-Boot aries собран; M4: booter собран (на телефоне не запускалось)

**Сделано.**
- Сверка с разметкой телефона: таблица MTD извлечена из ядра CM7 galaxysmtd (EFS
  `0x1D880000–0x1E500000`). Стоковый U-Boot aries опасен для неё (UBI по EFS, env в OneNAND,
  Update SPL) → своя безопасная сборка (D-011): `tools/build-uboot.sh`, `tools/uboot/`.
  `u-boot.bin` 429 760 байт, sha256 `2911fb03…dff4ef`; проверка опций/строк меню пройдена.
- Booter: GenericBooter + плата Galaxy S (`booter/plat-galaxys`, `booter/apply_galaxys.py`),
  DeviceTree `booter/devicetree/galaxys.dtsi`, сборка `tools/build-booter.sh` →
  `booter.bin` / `booter-dry.bin` (по 9,1 МБ: ядро S5PV210_GALAXYS + DT 5,7 КБ + пустой ramdisk).
  Проверено статически: `_start` = `0x32000000`, `.mach` встроен, размер < 32 МиБ.
- Файлы для владельца — `local/flash/` (+SHA256SUMS), инструкция `docs/hw/uboot.md`.

**Чем проверено:** только сборка и `nm/objdump`. QEMU-модели S5PV210 нет — ни U-Boot, ни booter
не запускались.

**Не сделано / риски:** кнопки меню U-Boot не проверены; переживает ли RAM-лог перезагрузку —
неизвестно; ramdisk iOS не влезает в образ booter'а (D-011).

**Дальше:** владелец — прошивка U-Boot в KERNEL, XNU probe, dry-run booter (фото, xnulog.bin);
затем боевой booter и разбор первых сообщений ядра (M5).

## 2026-12-19 — связь heimdall с телефоном

- heimdall 1.4.0 для Windows (`local/tools/heimdall/`, zip sha256 `5a117709…5787173a`); владелец
  поставил WinUSB через Zadig на `04E8:6601` (Download mode).
- `heimdall download-pit --no-reboot` — сессия прошла, PIT сохранён в `local/backup/i9000.pit`
  (хеш в `docs/hw/backup-hashes.txt`). Стандартный PIT I9000 (13 записей): KERNEL — 30 блоков по
  256 КиБ, начало = (1+1+40+5+5+20)·256 КиБ = `0x1200000`, размер `0x780000` — совпадает с
  `ONENAND_U_BOOT_OFFS` U-Boot aries и слотом из D-011. На телефон ничего не записано.

## 2026-12-19 — U-Boot прошит владельцем в KERNEL

- Владелец: `heimdall flash --KERNEL local/flash/u-boot.bin --no-reboot`. Первая попытка —
  «Protocol initialisation failed» (вторая сессия heimdall без перезапуска телефона), повтор —
  «KERNEL upload successful». Записан только KERNEL (`u-boot.bin` sha256 `2911fb03…dff4ef`).
- Дальше: первый запуск U-Boot, меню, XNU probe, dry-run booter.

## 2026-12-19 — первый запуск U-Boot и booter (dry-run) на телефоне

**Запущено на телефоне.** U-Boot стартовал, по таймауту выполнил «XNU boot»; booter (dry-run)
отработал до конца: ядро разложено с `0x40001000`, DeviceTree и boot_args собраны, стоп на
checkpoint 3. Фото: `docs/hw/logs/m4-booter-dry-run-1.jpg`.

**Проблемы.**
- Кнопки в меню U-Boot не считываются (громкость/Power). Причина не найдена (stdin
  `serial,gpio-keys`, драйвер gpio-keys в образе есть). Обход: пункт по умолчанию сам сохраняет
  на SD прошлый RAM-лог, дампы регистров и GPIO кнопок (`gph.bin`), показывает `coninfo`.
  U-Boot v2: sha256 `9ef3f693…6b49ccf79b`.
- Цвета: белый → фиолетовый, синий → красный, жёлтый → синий, зелёный пропал = R↔B и нет G:
  U-Boot оставил в WINCON0 HAWSWP (для 565). Booter теперь сбрасывает биты [18:15] и ставит WSWP,
  как Linux s3c-fb для 32 bpp.

**Дальше:** перепрошить U-Boot v2 в KERNEL, на SD — боевой booter (прыжок в XNU), фото экрана;
файлы с SD (`gph.bin`, `fimd.bin`, `xnulog-prev.bin`) — в `docs/hw/logs/`.

## 2026-12-19 — U-Boot v2: бутлуп, исправлено в v3

**Запущено на телефоне (видео владельца, кадр `docs/hw/logs/m4-uboot-v2-data-abort.jpg`).**
- `coninfo`: только `serial` (stdin) и `vidconsole` — **устройства gpio-keys нет**, отсюда мёртвые
  кнопки. Кнопки описаны только в DT `s5pc1xx-galaxys`; какой DT выбрал `guess_board()` — v3
  печатает `fdtfile`.
- `fatwrite` в `galaxys/…` → «FAT: illegal filename»: U-Boot 2018.09 не пишет в подкаталоги
  (чтение `galaxys/booter.bin` при этом работает).
- `data abort` (r7=`f2000000`) на `cp.l 0xf2000000 … 0x10`: чтение write-only регистров PL192
  (INTENCLEAR и далее) даёт ошибку шины → reset → снова меню → бутлуп. Booter не запускался.
  Ядро у VIC читает только IRQSTATUS — не затронуто.

**v3:** файлы в корень карты (`galaxys-*.bin`), VIC читается только `+0x00..+0x10`, GPH — только
CON/DAT/PUD, печать DT платы. sha256 `08fd4149…6d8c526a`. На телефоне ещё не запускалось.

## 2026-12-19 — U-Boot v3 на телефоне: снова бутлуп; v4 + проба железа в booter

**Запущено на телефоне (видео, кадр `docs/hw/logs/m4-uboot-v3-coninfo.jpg`).** Файлы
`galaxys-{fimd,clock,pwm}.bin` записались (`docs/hw/logs/probe-1/`), после «writing
galaxys-pwm.bin» (следом `cp.l 0xf2000000 … 5`) экран гаснет, через ~13 с — холодный рестарт.
`board DT: s5pv210-aries.dtb` — `guess_board()` не узнал I9000 → нет gpio-keys.

**Дампы.** FIMD: 480×800 RGB565, буфер U-Boot `0x4CB00000` (внутри RAM XNU), stride 960,
WINCON0 `0x00010015` (HAWSWP — подтверждает разбор цветов). APLL 800 МГц, MPLL 667 МГц,
PCLK_PSYS 66,7 МГц (= fallback таймера ядра). PWM: U-Boot гоняет таймер 4 (prescaler1 16, 1/4).

**v4:** из автосохранения убраны VIC/GPIO; `guess_board()` принудительно BOARD_GALAXYS (патч
0003). sha256 `3900b149…0c73a46d29`.
**Booter:** `galaxys_probe_hw()` — свои векторы (VBAR), чтение с перехватом undef/data abort:
SCR (Secure/Non-secure), NSACR, VIC0–3 IRQSTATUS/INTENABLE/PERIPHID, TZIC0, TZPC0, GPH2/3, PWM,
UART2, CHIPID; dry-run в конце повторяет отчёт на чистом экране. Вопрос: доступен ли VIC из
текущего режима CPU — от этого зависит драйвер прерываний ядра.

## 2026-12-19 — U-Boot v4 + проба booter на телефоне: VIC доступен, CPU в Secure

**Запущено на телефоне (фото `docs/hw/logs/m4-booter-probe-1.jpg`).** U-Boot v4 больше не
падает, dry-run booter дошёл до конца. Цвета исправлены (полоса dry-run — фиолетовая, как задумано).
- `cpsr 600001d3` (SVC, IRQ/FIQ запрещены), VBAR U-Boot `4ca72000`, ID_PFR1 `00000011`.
- **SCR = 0 → Secure world** (NS=0): TrustZone не мешает, ядро работает в Secure.
- Все 22 чтения (VIC0–3 IRQSTATUS/INTENABLE/PERIPHID, TZIC0, TZPC0, GPH2/3, PWM, UART2, CHIPID)
  **прошли без abort** при выключенной MMU. Значит, падение U-Boot на VIC — особенность U-Boot
  (вероятно, его таблицы MMU/атрибутов), а не железа; для ядра VIC доступен.
- Значения не напечатались: мини-printf GenericBooter не знает `%-14s` (сдвиг аргументов).
  Исправлено на `%s`.

**Дальше:** на SD — боевой booter (прыжок в XNU), видео экрана.
- Владелец: **кнопки в меню U-Boot заработали** — причина была в `guess_board()` (выбирался DT
  aries без gpio-keys), принудительный BOARD_GALAXYS (патч 0003) исправил.

## 2026-12-19 — ПЕРВЫЙ ЗАПУСК XNU НА ТЕЛЕФОНЕ: ядро дошло до ожидания корневого диска

**Запущено на телефоне** (U-Boot v4 → booter `77fc9b49…` → mach_kernel S5PV210_GALAXYS),
фото `docs/hw/logs/m5-xnu-first-boot-root-wait.jpg`. Консоль ядра на экране (`-galaxys-kprintf-fb`),
цвета верные. Последние строки: `mbinit: done [24 MB total pool size, (16/8) split]`,
`bsd_autoconf: calling kminit`, `lo0/gif0/stf0: attached`,
`Added memory device md0/rmd0 … for 0x1000` (пустой ramdisk-заглушка 4 КБ),
`Waiting on <dict>…IOProviderClass IOMedia…Content Apple_HFS…` — ждёт корень.

**Что это доказывает:** MMU/VM ядра на 384 МиБ с `0x40000000`, исключения, timebase/тик
(PWM3/PWM4 — иначе не дошло бы до BSD), VIC, framebuffer из boot_args, IOKit platform
(AppleARMPE по DeviceTree), BSD init — работают на железе. Критерий M5 (консоль/таймер/IRQ) —
выполнен по экрану; RAM-лог ядра пока не пишется.

**Не работает / дальше:** корня нет — ramdisk пустой, драйвера SD нет. Варианты: (1) настоящий
ramdisk 24 МиБ — не влезает в 32 МиБ при загрузке booter на `0x32000000`, нужно грузить ниже
(`0x30800000`, до 56 МиБ) → U-Boot v5; (2) SDHCI-драйвер (M6).

## 2026-12-19 — U-Boot v5 + booter с ramdisk darwin-on-arm (D-012), собрано

- QEMU (лабораторное ядро ARMPBA8, `rd=md0 debug=0x8 serial=3 -v`): `BSD root: md0`,
  `launchd[1] has started up`, fsck — ramdisk рабочий.
- booter слинкован на `0x30800000`; U-Boot v5 грузит туда (`146b65a9…f4b204b6`).
  Командная строка теперь через сгенерированный `bootargs.h` (пробелы ломали `make -D`).
  `RAMDISK=darwin tools/build-booter.sh` → booter.bin 34,3 МБ (`b6f2fea9…bb01773f18a`),
  cmdline `rd=md0 -v debug=0x8 serial=3 -galaxys-kprintf-fb` проверена `strings`.
- Ядро S5PV210_GALAXYS с этим ramdisk не запускалось (в QEMU — только ARMPBA8).

## 2026-12-19 — userland Darwin на телефоне: launchd стартовал, затык на sysctl

**Запущено на телефоне** (U-Boot v5, booter `b6f2fea9…`, ramdisk darwin-on-arm, `rd=md0`), видео
владельца, кадр `docs/hw/logs/m5-darwin-ramdisk-stall-sysctl.jpg`:
`launchd[1] has started up`, `Verbose boot, will log to /dev/console`, `posix_spawn … /bin/launchctl`,
`lo0: attached v2 protocol`, rc: «Welcome to Darwin/BSD on ARM platforms», «Tuning kernel
parameters», `exec_mach_imgact` (первый `sysctl`) — и экран неподвижен 30+ с. В QEMU дальше идут
«Setting hostname», fsck.

**Гипотеза:** не приходят тик-прерывания PWM4 (timebase при этом идёт — `absolute_time`
растёт), процесс с таймаутом не просыпается. **Диагностика (патч 0013 обновлён):**
квадрат 16×16 в правом верхнем углу меняет цвет каждые 250 тиков (`GalaxyS_heartbeat`), лог ядра
дописывается в RAM-лог `0x34F00000` после лога booter'а. Ядро `25c6c5ee…`, booter `be2053ca…`.

## 2026-12-19 — Darwin на Galaxy S дошёл до `login:`

**Запущено на телефоне** (U-Boot v5, booter `be2053ca…`, ядро `25c6c5ee…`, ramdisk darwin-on-arm),
фото `docs/hw/logs/m5-darwin-login-prompt.jpg`: rc прошёл дальше «Tuning kernel parameters»,
fsck_hfs на `/dev/rmd0` (первый проход — `EXITED WITH SIGNAL 8`, safe fsck — «The volume sysroot
appears to be OK», как и в QEMU), `posix_spawn /usr/libexec/getty`, на экране
**`Darwin/BSD (iPhone) (console)` / `login:`**. Квадрат-heartbeat в правом верхнем углу виден —
тик-прерывания приходят.

**Про прошлый «затык»:** с этой сборкой не повторился; отличие ядра — только heartbeat и RAM-лог,
на планирование они не влияют. Вероятнее, прошлый прогон просто медленно шёл (видео обрывалось
через ~30 с неподвижности) — не доказано.

**Не работает:** ввода нет (ни клавиатуры, ни драйверов кнопок/тача в ядре) — к `login:` не
подойти. Дальше: ввод (кнопки GPIO / тач по I2C) или SDHCI (M6, корень iOS на microSD).

## 2026-12-19 — M6: драйвер microSD (SDHCI2) собран, тест чтения подготовлен

- `work/galaxys/GalaxySSDHCI.cpp` + патч 0015, регистрация/включение — в обновлённом 0012 (D-013).
  Само-тест при старте: печать версии/регистров SDHCI, тип карты и объём, чтение MBR и таблица
  разделов (`[galaxys-sd] …`). По умолчанию только чтение.
- Сборка ядра S5PV210_GALAXYS OK (`1347ba1e…`); booter с ramdisk darwin `592755f2…`.
  Сборка ARMPBA8 после изменения 0012 не повторялась.
- **Не запускалось на телефоне.** Ожидаемое на экране: строки `[galaxys-sd]` между IOKit-сообщениями
  и `BSD root: md0`, потом тот же `login:`.

## 2026-12-19 — M6: первый запуск драйвера на телефоне (видео IMG_2127)

- **Запущено на телефоне.** Драйвер стартовал: `SDHCI2 version 2401 … present 01fa0000 clk 020x …
  cd-gpio low (card)`. PRESENT bit16 = 0: card-detect контроллера не подключён (CD идёт через GPIO).
- `card init error` (код на видео не читается, rca ненулевой → карта ответила на CMD3).
  Вероятная причина: ожидание «transfer complete» после R1b (CMD7), а у Samsung SDHCI его нет
  (Linux: `SDHCI_QUIRK_NO_BUSY_IRQ`).
- Дальше паника в bsd_init: `Attempting to use a recover routine on a kernel map thread`, data abort в
  `mcache_free` ← `m_free` ← `kev_post_msg` ← `iptap_init`. Без драйвера та же загрузка доходила до
  `login:`. Подозрение: освобождение IOMemoryMap регистров/буфера после неудачного start
  (кадр: `docs/hw/logs/m6-sdhci-run1-panic.png`).
- Исправлено: R1b — опрос DAT0 в PRESENT; при неудаче ресурсы не освобождаются; печать шага, статуса
  и CONTROL2/3/4. Ядро `411d587c…`, booter `27108796…`. Не запускалось.

## 2026-12-19 — M6: microSD читается из XNU на телефоне

- **Запущено на телефоне** (booter `27108796…`). Лог из RAM (U-Boot → Dump RAM log, работает):
  `docs/hw/logs/m6-sdhci-run2-xnulog.txt`, фото `m6-sdhci-run2-login.jpg`.
  - U-Boot оставил: CONTROL2 `c00f4120`, CONTROL3 `00008080`, CONTROL4 `00030000`, CLK `020f`
    (делитель /4), HOST `0e02` (4 бит, normal speed, питание 3.3 В), CAPS `05e80080`.
  - Карта: SDHC, 61 132 800 секторов (29 850 МиБ), MBR 55aa, раздел 1 тип 0c (FAT32 LBA) с 2048.
    Чтение CMD17 на делителе U-Boot прошло. Режим READ-ONLY.
- Исправление R1b (опрос DAT0) сработало: init дошёл до конца. Паники нет, загрузка до `login:`.
- RAM-лог через перезагрузку по Power сохраняется — видео больше не обязательно.
- Не проверено: многоблочное чтение (CMD18) и чтение IOMedia/разделов через IOKit (в логе этого не видно),
  запись.

## 2026-12-19 — M6: образ microSD с iOS 6 (корень disk0s2), проверен в QEMU

- `tools/make-sdcard.sh` (D-014): p1 FAT32 256 МиБ с booter'ами, p2 rootfs (fstab → disk0s2/disk0s3),
  p3 /private/var. Образ `cd961d00…` → `local/flash/sdcard-ios6/`. fsck_hfs (Linux) по rootfs — OK
  (после копии запасного VHB, которую не пишет `hdutil grow`).
- Драйвер: запись только внутрь MBR-разделов 0xAF (защита FAT32). Ядро `bee279b7…`.
  Booter `1cb8ddfe…` (`rd=disk0s2 galaxys_sd_rw=1 … galaxys_ios6=1`), fallback `booter-ramdisk.bin`
  `7eb6a578…`. В Docker-образ ipsw-tools добавлены dosfstools/mtools/fdisk.
- **Запущено в QEMU** (лабораторное ядро ARMPBA8 + PL181, тот же образ, дополненный до 4 ГиБ):
  `BSD root: disk0s2`, `/dev/disk0s2 on / (hfs, read-only)`, `/dev/disk0s3 on /private/var`,
  launchd запускает службы (installd, lskdd, mstreamd…). Лог `docs/logs/m6-qemu-sdcard-disk0s2.log`.
- На телефоне не запускалось; запись драйвера GalaxySSDHCI (CMD24/25) на железе не проверена.

## 2026-12-19 — M6: iOS 6.1.3 загружается с microSD на телефоне

- **Запущено на телефоне**, образ `cd961d00…`, booter `1cb8ddfe…`. Лог из RAM:
  `docs/hw/logs/m6-ios6-sdroot-run1-xnulog.txt`, фото `m6-ios6-sdroot-run1.jpg`.
  - Драйвер видит MBR образа (p1 0c, p2/p3 af → writable), карта read-write.
  - `BSD root: disk0s2`; `/dev/disk0s2 on / (hfs, read-only, journaled)`; `/dev/disk0s3 on /private/var`.
  - launchd запускает службы (UserEventAgent, wifid, awdd, timed, misd, backboardd, mDNSResponder, imagent…).
  - Ни одной ошибки `[galaxys-sd] read/write … failed`. Запись в /private/var шла (syslog.pid, utmpx),
    но то, что данные дошли до карты корректно, ещё не проверено (покажет fsck при следующей загрузке).
  - HFS: на корне 4095 свободных блоков («Very Low Disk») — корень только для чтения, некритично.
- Падения в цикле (launchd перезапускает): `powerd` — EXC_BAD_INSTRUCTION в CF (как в QEMU, D-009);
  **`syslogd` — EXC_BAD_ACCESS** (translation fault на границе 1 МиБ, pc 0x39a8ed74 в libsystem,
  r3=0x01010101 — похоже на strlen/memchr за конец буфера). В QEMU syslogd не падает. Системные
  вызовы до падения (первые 32) совпадают с QEMU. Причина не найдена.
- Также в цикле: mDNSResponder, imagent, backboardd (как в QEMU).
- Нумерация: по PLAN это **M7** (M6 — дисплей); записи выше с «M6» относятся к M7. Лог → `docs/logs/m7-userland.txt`.

## 2026-12-19 — syslogd на телефоне: strlen по неотображённому указателю; M6: экран для iOS

- **Падение syslogd** (лог `docs/logs/m7-userland.txt`). Сдвиг общего кэша на телефоне 0x873000
  (`shared_region map … slide=`). pc 0x39a8ed74 → `_strlen+0x1c` (libsystem_c); вызывающая функция
  libsystem_c `(msg, key, value, op)` с лимитом 800 (ASL). `strlen(value)` падает на первом слове:
  r6 = указатель = адрес сбоя (выровнен по странице: 0x02700000, 0x00fe6000…). Гипотеза: OOL-буфер
  ASL-сообщения (id 118), полученный syslogd, не отображается. Приём id 118 (ASLIPC) одинаков на
  телефоне и в QEMU. Патч **0016**: при фатальном data abort — код vm_fault, запись карты по адресу,
  цепочка кадров. Разобрать по следующему логу.
  `powerd` = `CoreFoundation+0x65d4` (как D-009).
- **M6 этап B** (D-015): `IOS7LabDisplay` + адаптер `GalaxySLabDisplay.h`; iOS видит 640×960,
  показ — масштаб 3/4 на панель 480×720 (поля 40 px). Сборка OK. Лабораторное ядро ARMPBA8
  после правки 0012/0015 пересобрано; **в QEMU** backboardd так же получает поверхность
  (`surface lookup id=1`) — регрессии нет. На телефоне не запускалось.
- Ядро `8ea9b030…`, booter `08ffa229…` → `local/flash/sdcard-ios6/booter-sdroot.bin`.

## 2026-12-19 — M6 на телефоне, прогон 1 (фото `m6-display-run1.jpg`, лог `m6-display-run1-xnulog.txt`)

- **Запущено на телефоне.** `galaxys display: … pool phys 41639000 size 28348416`; AppleCLCD/IOSurfaceRoot
  зарегистрированы; backboardd открыл framebuffer, получил основную поверхность (`surface lookup id=1`).
  Дальше запустились SpringBoard, lockbot, DataMigrator. Кадра (`iOS display: first frame`) нет.
- Затык: IOSurface selector 0 (создание по словарю, 366 байт) → `kIOReturnUnsupported`: лабораторный
  драйвер принимает только побайтно совпадающий XML от iOS 7. Для телефона добавлен разбор словаря
  (IOSurfaceWidth/Height/PixelFormat/BytesPerElement/BytesPerRow/AllocSize) с печатью запроса.
- `Data/Stack execution not permitted: backboardd … rw` (в QEMU так же у mediaserverd) — пока не разбирал.
- **syslogd в этом прогоне не падал** (ни одного `galaxys fault`). Падение было непостоянным.
- powerd в цикле (как раньше). Ядро `38d0d1bc…`.

## 2026-12-19 — M6 прогон 2: зависание сразу после `launchctl` (дважды)

- **Запущено на телефоне** (ядро `38d0d1bc…`). Дважды подряд: после `spawn … path=/bin/launchctl` — тишина,
  квадрат-heartbeat не меняется (тиков нет → CPU стоит с выключенными прерываниями или шина висит).
  Лог `docs/hw/logs/m6-display-run2-hang-xnulog.txt`, фото `m6-display-run2-hang.jpg`.
  Драйвер SD и экран инициализировались как раньше; slide 0x2a1b000 (фото: 0x732000).
- Новый код ядра (разбор словаря IOSurface) так рано не исполняется. Прошлые загрузки этот этап
  проходили; прошлый прогон много писал на карту (первая большая запись драйвером).
  Гипотеза: содержимое карты испорчено записью. Проверка: снять начало карты
  (`tools/windows/dump-sdcard.ps1`, только чтение) и сравнить с образом.
- Владелец: после того как карту вынули из ПК и вставили обратно, та же карта и тот же booter прошли
  дальше `launchctl`. Содержимое карты между зависаниями и удачной загрузкой не менялось →
  гипотеза «запись испортила карту» маловероятна; зависание непостоянное (третий случай после
  sysctl на ramdisk и двух у launchctl). Дамп карты не снимали. `tools/windows/dump-sdcard.ps1`
  (только чтение, проверен на файле в PowerShell 5.1) оставлен на будущее.

## 2026-12-19 — M6 прогон 3: паника на невыровненном доступе из процесса; патч 0017

- **Запущено на телефоне** (ядро `38d0d1bc…`, slide 0x2bb9000). Дошло до SpringBoard (поверхность id=1
  получена), затем `Fatal exception: sleh_abort: alignment fault` в **режиме пользователя**:
  pc 0x33c24202 = CoreFoundation `CFEqual` (`ldrd r0,r1,[r5]`), r5 = far = 0x4202a05f (мусорный
  CF-указатель). Ядро паникует на любом alignment fault, вместо того чтобы отдать процессу
  EXC_BAD_ACCESS. Дальше `Debugger()` выполняет `bkpt` → debug-event prefetch abort при
  `__abort_count=1` → `recursive abort` в цикле (экран залит повторами, первая паника уехала).
  Лог `docs/hw/logs/m6-display-run3-xnulog.txt`, фото `m6-display-run3-recursive-abort.jpg`.
- Патч `0017-galaxys-user-alignment-fault.patch` (только GALAXYS, поверх 0007/0010/0016):
  alignment fault из user mode → `doexception(EXC_BAD_ACCESS, EXC_ARM_DA_ALIGN, far)` + строка
  `galaxys: <proc>[pid]: user alignment fault …`; `bkpt` из Debugger во время фатального abort
  перешагивается (отчёт остаётся на экране, затем Halt). Собрано: ядро `b1b32354…`,
  booter-sdroot `2f997a3c…`. На телефоне ещё не запускалось. Чей процесс передал мусор в CFEqual —
  станет видно по новой строке.

## 2026-12-19 — M6 прогон 4: 0017 работает; паника pageout на «слайднутой» странице; патч 0018

- **Запущено на телефоне** (ядро `b1b32354…`). Ядро больше не падает на сбоях процессов: powerd
  получает EXC_BAD_INSTRUCTION в CoreFoundation и перезапускается (как D-009), система идёт дальше.
- backboardd: основная поверхность id=1, `surface open`, затем
  `Data/Stack execution not permitted: backboardd[pid 39] at 0x29f3000, rw` (у mediaserverd такое же
  было и в QEMU). Запроса selector 0 (создание поверхности по словарю) в этом прогоне нет. SpringBoard
  остановлен launchd и запущен заново.
- Через ~247 с: `panic: slid page … not allowed on this path dirty=1 slid=1 off=0xa676000`
  (`vm_pageout_iothread_continue`). На телефоне (384 МиБ) впервые нехватка памяти, `vm_pageout_scan`
  отправил «грязную» страницу объекта общего кэша (файл dyld_shared_cache, на который
  накладывается slide) на запись в файл. В QEMU памяти хватает, путь не срабатывал.
- Патч `0018-galaxys-discard-slid-shared-cache-pages.patch` (только GALAXYS): такие страницы
  выбрасываются как чистые (при следующем обращении vm_fault читает файл и накладывает slide
  заново), печать `galaxys: discarding slid shared-cache page …` (до 8 раз). Собрано: ядро
  `878b5ffd…`, booter-sdroot `0a7800eb…`. На телефоне ещё не запускалось.
- Открыто: откуда давление на память (пул экрана 27 МиБ + перезапуски), исполнение из rw-страницы
  в backboardd.

## 2026-12-19 — M6 прогон 5 (ядро `878b5ffd…`); причина падения powerd

- **Запущено на телефоне.** Паники нет (лог `docs/hw/logs/m6-display-run5-xnulog.txt` снят до
  нехватки памяти; строк `discarding slid` нет). Картина как в прогоне 4: backboardd получил
  поверхность id=1, второй клиент IOSurface и selector 0 не появились, SpringBoard остановлен
  launchd («Stopping job») и запущен заново; powerd падает каждые несколько секунд.
  Диагностика 0016 сработала один раз: `configd code=1` по адресу без отображения (разбор позже).
- **powerd (D-009, «CoreFoundation+0x65d4»):** разобран по общему кэшу. Стек:
  powerd → IOKit `IOPMCopyPMPreferences`-обёртка → `IOPMCopyPowerProfiles` → дописывание
  умолчаний в «Battery Power» → `CFDictionarySetValue` → CF HALT (словарь неизменяемый, бит 6
  `_cfinfo`). IOKit ищет `IOPower:/IOPowerConnection/IOPMrootDomain`, читает свойство
  `SystemPowerProfileOverrideDict`: если оно есть — делает изменяемые копии профилей из
  `powerd.bundle/com.apple.SystemPowerProfileDefaults.plist`; если нет и нет `SystemPowerProfiles` —
  идёт запасным путём по неизменяемым данным SCPreferences и падает. На iPhone свойство
  публикует платформенный драйвер; наше ядро — нет.
- Правка (0012, AppleARMPE::start, только GALAXYS): пустой `SystemPowerProfileOverrideDict` на
  IOPMrootDomain. Решение D-016.
  Собрано: ядро `a8a47444…`, booter-sdroot `ea223c84…`. На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 6 (ядро `a8a47444…`): powerd жив; выброс слайднутых страниц ломает процессы

- **Запущено на телефоне.** powerd больше не падает (0 строк `powerd[`; раньше — каждые несколько
  секунд): `SystemPowerProfileOverrideDict` сработал. Лог `docs/hw/logs/m6-display-run6-xnulog.txt`,
  фото `m6-display-run6.jpg`, `m6-display-run6-wifid.jpg`.
- По-прежнему: backboardd — основная поверхность id=1, новых поверхностей нет; SpringBoard
  останавливается launchd и перезапускается. installd — alignment fault (0017 отдал процессу
  EXC_BAD_ACCESS, система жива). wifid — NULL+4 (нет Wi-Fi iPhone, ожидаемо).
- При нехватке памяти 8× `discarding slid shared-cache page` (0018), и сразу после — syslogd и
  notifyd в цикле `prefetch abort at 0x00000000`, SpringBoard — data abort по 0x14. Выброс этих
  страниц теряет данные. 0018 переделан: такие страницы остаются в памяти (`goto reactivate_page`),
  печать `galaxys: keeping slid shared-cache page … resident`. Файл патча переименован в
  `0018-galaxys-keep-slid-shared-cache-pages.patch`. D-016 п.2 обновлён.
  Собрано: ядро `98930014…`, booter-sdroot `57bd5621…`. На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 7 (ядро `98930014…`): паника ERESTART в mediaserverd; патч 0019

- **Запущено на телефоне.** Через ~131 с: `panic: unix_syscall: restarting syscall`
  (`bsd/dev/arm/unix_syscalls.c:469`), процесс mediaserverd. Фото `m6-display-run7-panic.jpg`.
  В xnu-hd2 ERESTART (повтор системного вызова, например после сигнала с SA_RESTART) не
  реализован — и в `unix_syscall`, и в `unix_syscall_return`.
- Патч `0019-galaxys-restart-syscall.patch` (только GALAXYS): pc откатывается на `svc`
  (2 байта Thumb / 4 ARM), флаг C снимается; регистры с аргументами не тронуты, вызов
  повторяется. Добавлено в D-016 (п.4).
- Лог прогона 7 (`docs/hw/logs/m6-display-run7-xnulog.txt`): паника ERESTART — **следствие**.
  Первичное: сразу после `(com.apple.SpringBoard) Stopping job...` упал **launchd** (pid 1):
  NULL+8 в liblaunch `launch_data_dict_insert+0x48` (обход ключей словаря, ключ = NULL).
  Стек по /sbin/launchd (slide 0x19000): `xpc_pipe_try_receive` → обработчик запроса → обход
  дерева задач (0xa644) → экспорт задачи в launch_data (0x75ec, вставки
  integer/string-полей). NULL-ключ получается, если в liblaunch выделение памяти вернуло NULL.
  Строк `keeping slid` в этом прогоне нет. Затем launchd форкнул `/usr/bin/sample` (ENOENT) и
  пошла перезагрузка (`syncing disks... Killing all processes`), во время которой mediaserverd
  получил ERESTART → паника (0019 её убирает).
- Диагностика 0016 дополнена строкой `galaxys mem: free/active/inactive/wired` при каждом
  фатальном сбое процесса (до 24 раз), чтобы проверить гипотезу о нехватке памяти.
  Собрано (0016 с памятью + 0019): ядро `7849ee7d…`, booter-sdroot `df997656…`. На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 8 (ядро `7849ee7d…`): гипотеза о нехватке памяти опровергнута; syslogd

- **Запущено на телефоне.** Лог `docs/hw/logs/m6-display-run8-xnulog.txt`, фото
  `m6-display-run8-syslogd.jpg`. При сбоях свободно 30–44 тыс. страниц (117–170 МиБ) →
  падения launchd/syslogd не от нехватки памяти. SpringBoard снова остановлен launchd; launchd
  в этот раз не упал.
- syslogd: первый сбой (pid 48) и затем каждый перезапуск — `strlen` по адресу за концом
  отображённой области. Стек: syslogd (0xabcf) → liblaunch +0x49bc (по коду — разбор журнала
  launchd, `_vprocmgr_log_drain`): MIG-вызов к launchd возвращает OOL-буфер и его размер; цикл
  идёт по записям (`obj_sz` в +0x48), переводит смещения +0x28/+0x30/+0x38/+0x40 в указатели
  и вызывает колбэк syslogd → `asl_set(…,"Sender",…)`. Указатель выходит за конец буфера
  (например, буфер 0x1bc000–0x44a000, адрес 0x534000), т.е. содержимое/размер буфера не
  сходятся. Журнал launchd после сбоя остаётся, поэтому каждый новый syslogd падает снова.
- Патч `0020-galaxys-ool-receive-trace.patch`: печать `galaxys ool: <proc> rcv … size … copy type …`
  для всех OOL-приёмов syslogd и всех OOL ≥ 64 КиБ (до 48 строк).
  Собрано: ядро `ccf75571…`, booter-sdroot `4665c267…`. На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 9 (ядро `ccf75571…`): OOL syslogd в норме; mediaserverd и SpringBoard

- **Запущено на телефоне.** Лог `docs/hw/logs/m6-display-run9-xnulog.txt`, фото `m6-display-run9.jpg`.
  syslogd не падал. Журнал launchd пришёл к syslogd OOL-буфером 86128 байт (copy type 1,
  kr 0); остальные OOL syslogd — сообщения ASL по 200–400 байт (copy type 3). launchctl,
  UserEventAgent, lockdownd получают от launchd OOL по 20/10 МиБ (виртуальная копия) — проверить
  позже. Сравнить с адресом сбоя syslogd не удалось (сбоя не было).
- Перед остановкой SpringBoard: `Data/Stack execution not permitted: mediaserverd[51] at 0x151b000 rw`
  → mediaserverd перезапущен (pid 83) → снова то же у pid 83 (0xbd000) → сразу
  `(com.apple.SpringBoard) Stopping job...`. То же сообщение у backboardd и MobileStorageMounter.
  Адреса выровнены по странице — похоже на трамплины блоков ObjC (libobjc делает их через
  `vm_remap` страницы кода общего кэша; новая страница должна быть r-x). Гипотеза: SpringBoard
  останавливают из-за неработающего mediaserverd, а тот падает из-за неверных прав после `vm_remap`.
- Патч `0021-galaxys-vm-remap-trace.patch`: печать `galaxys remap: <proc> src … -> … cur/max;
  entry sub/prot/off/needs_copy` для пользовательских `vm_remap` (до 40 строк).
  Собрано: ядро `70766884…`, booter-sdroot `a059f803…`. На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 10 (ядро `70766884…`): vm_remap ни при чём; awdd

- **Запущено на телефоне.** Лог `docs/hw/logs/m6-display-run10-xnulog.txt`, фото `m6-display-run10-awdd.jpg`.
  Ни одной строки `galaxys remap:` — пользовательских `vm_remap` не было, гипотеза о трамплинах
  через `vm_remap` опровергнута. Сообщение «Data/Stack execution not permitted» печатает vm_fault
  с адресом, усечённым до страницы, — значит, это не обязательно начало страницы: процессы
  (MobileStorageMounter 0x2d000, backboardd 0x29ef000, mediaserverd 0x148c000) прыгают в данные
  кучи. Снова сразу за сбоем mediaserverd — `(com.apple.SpringBoard) Stopping job...`.
- awdd (pid 28): NULL-разыменование в libprotobuf (+0x52a32) во время статических
  инициализаторов libAWDProtobuf (кадры dyld 0x2fe4…). Служба диагностики, не критично.
- Чтобы узнать, кто и почему останавливает SpringBoard, в 0020 добавлена печать текста
  сообщений syslog, которые получает syslogd (`galaxys asl: <Sender>: <Message>`, до 300 строк).
  Собрано: ядро `744b09ca…`, booter `d8ca0b1d…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`; с этого прогона booter для SD собирается `tools/build-booter-sdcard.sh` сразу под именем и путём на карте). На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 11 (ядро `744b09ca…`): снова тихая остановка после запуска launchctl

- **Запущено на телефоне.** Лог `docs/hw/logs/m6-display-run11-hang-xnulog.txt`, фото
  `m6-display-run11-hang.jpg`. Лог обрывается на `spawn trace … path=/bin/launchctl` (pid 10) —
  та же строка 192, что в прогоне 2. В нормальном прогоне сразу после неё идёт
  `port_context64` от launchctl, т.е. launchctl не доходит до инициализации libSystem (стоит
  в dyld или в ядре при создании процесса). С ASLR общего кэша не связано (слайды остановок
  0x2a1b000 и 0x3177000, успешных — между ними).
- Патч `0022-galaxys-hang-watchdog.patch`: поток ядра раз в 5 с проверяет длину RAM-лога;
  если 20 с не растёт — печатает все пользовательские потоки (`galaxys hang: <proc>[pid] state
  wait cont pc lr sp cpsr`) и работающие потоки ядра, не более 3 раз. Для этого в
  `pe_s5pv210_galaxys.c` (0013) добавлена `galaxys_ramlog_length()`. Нет вывода после
  остановки → ядро стоит с выключенными прерываниями.
  Собрано: ядро `a86b11a0…`, booter `7c2738ea…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`).
  На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 12: сторожевой поток молчит → ядро стоит без прерываний; кольцо событий

- **Запущено на телефоне** (ядро `a86b11a0…`): снова остановка сразу после запуска launchctl,
  с другой картой microSD — то же самое (не карта). Строк `galaxys hang` нет, квадрат-пульс в
  углу (рисуется из прерывания таймера каждые 250 тиков) не меняет цвет → тики прекратились:
  ядро крутится с выключенными прерываниями (или в цикле исключений). Шторм IRQ дал бы панику,
  таймер в режиме не-tickless не выключается → остаётся зависание ядра с IRQ off.
- Проверено и отброшено: некогерентность кэшей (вся память и линейное отображение ядра —
  write-through, I-кэш сбрасывается при каждом сбросе TLB и переключении контекста); драйвер SD
  (опрос с тайм-аутами, IOLock, прерывания не выключает).
- Патч `0023-galaxys-kernel-event-crumbs.patch` + `pe_s5pv210_galaxys.c` (0013): последние 64 КиБ
  области RAM-лога — кольцо событий ядра (BSD-вызовы с pid/номером/pc, mach_msg, data/prefetch
  abort с far/pc/fsr/режимом/вложенностью, переключения потоков с pid), у каждого — номер тика.
  Переживает сброс и выгружается тем же Dump RAM log. Разбор: `tools/galaxys-xnulog.py`
  (проверен на синтетическом дампе). Ядро `d76d9f31…`.
  Собрано: booter `ab207573…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`). На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 13 (ядро `d76d9f31…`): syslog показал, что iOS не знает, что за устройство

- **Запущено на телефоне**, зависания на launchctl в этот раз не было. Лог
  `docs/hw/logs/m6-display-run13-xnulog.txt` (+ `-crumbs.txt`, 392 тыс. событий, кольцо работает).
  300 строк `galaxys asl:` — первые ~60 с загрузки (до остановки SpringBoard лимит не дотянул).
- Главное: libMobileGestalt во всех процессах (backboardd, mediaserverd, installd, UserEventAgent…)
  пишет `Could not open …/SpringBoard.app/samsung,aries.plist`, `Could not get device class`,
  `can't load capabilities … and can't figure out device type`; lockdownd —
  `product_type: Samsung Galaxy S GT-I9000`. Причина — корень DeviceTree телефона
  (`compatible = "samsung,aries", …`, `model = "Samsung Galaxy S GT-I9000"`), тогда как план
  (PLAN 6.2) требует идентичность N90AP. В rootfs есть `SpringBoard.app/N90AP.plist`.
  Без класса устройства и возможностей SpringBoard/backboardd/mediaserverd работать не могут —
  вероятная причина остановок SpringBoard.
- Исправлено в `booter/devicetree/galaxys.dtsi`: `compatible = "N90AP", "iPhone3,1", "AppleARM",
  "samsung,aries", "samsung,s5pv210"`, `model = "iPhone3,1"`, `target-type = "N90"`. AppleARMPE
  сопоставляется по `AppleARM` (KernelConfigTables) — остаётся. Booter `7803fa04…` (ядро то же),
  строка N90AP в booter есть. На телефоне ещё не запускалось.
- Прочее из syslog: нет AppleKeyStore (securityd/wifid/installd), sandbox `Policy not found`,
  `Inappropriate ioctl` на классы защиты HFS — ожидаемо для порта, разбирать после экрана.

## 2026-12-19 — M6 прогон 14 (DeviceTree N90AP): класс устройства есть, поверхности создаются; формат SwapEnd iOS 6

- **Запущено на телефоне.** Лог `docs/hw/logs/m6-display-run14-xnulog.txt` (+ `-crumbs.txt`). Картинки нет.
- После смены DeviceTree ошибки `samsung,aries.plist` / `Could not get device class` исчезли.
  Впервые пришли запросы selector 0 (createOffscreen по XML-словарю iOS 6): три поверхности
  640×960 BGRA (id 2–4) созданы и отображены (разбор словаря из прогона 1 работает).
  Затем framebuffer: method 2, 4 (SwapBegin) и один method 5 (SwapEnd) с `struct-in=216`.
  Ядро ждёт формат iOS 7 (0x138 байт) и вернуло ошибку, **не завершив транзакцию** — все
  следующие SwapBegin получили бы kIOReturnBusy, вывод кадров встал. Потом SpringBoard остановлен.
- Формат iOS 6 восстановлен по коду IOMobileFramebuffer 10B329 (таблица функций, заполняемая
  в IOMobileFramebufferOpen): SwapEnd = `IOConnectCallStructMethod(conn, 5, handle+0x10, 0xd8)`;
  слово 0 — транзакция от SwapBegin (selector 4), слова 1–3 — ID IOSurface слоёв 0–2
  (SwapSetLayer), 4–15 и 34–45 — прямоугольники слоёв, 46 — маска заданных слоёв, 47 — маска
  изменённых.
- Патч `0024-galaxys-ios6-swap-submit.patch`: для 0xd8 байт — транзакция всегда завершается,
  слой 0 показывается через `ios7lab_present_owned_scanout`, печать `galaxys swap6:` (слова
  payload первых 6 раз, результат вывода).
  Собрано: ядро `c8465878…`, booter `ad9ca60b…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`). На телефоне ещё не запускалось.

## 2026-12-19 — M6 прогон 15 (ядро `c8465878…`): до SwapEnd не дошло; «Data/Stack execution» — ложная тревога

- **Запущено на телефоне.** Лог `docs/hw/logs/m6-display-run15-xnulog.txt`. Картинки нет. backboardd
  открыл framebuffer (методы 7, 15, 22, 8, 33, 27, 19, 3), но поверхностей и SwapEnd в этот раз
  не было; затем `(com.apple.SpringBoard) Stopping job...`. Строк `galaxys swap6` нет.
- «Data/Stack execution not permitted» у backboardd/mediaserverd/MobileStorageMounter — **не
  сбой**: сообщение печатает `vm_map_lookup_locked` (bsd/vm/vm_unix.c), а вызывает его
  предвыборка следующей страницы в `sleh_abort` (trap.c: если pc в последних 16 байтах страницы,
  `vm_fault(page + 4K, EXEC|READ)`, результат игнорируется). Если за кодом идёт __DATA (бандлы и
  dylib вне общего кэша), печатается это сообщение, а процесс живёт дальше (pid backboardd 39 не
  меняется, регистров/EXC_BAD_ACCESS нет). Гипотеза из прогонов 9–10 о прыжках в данные снята.
- Буфер `galaxys asl:` (300 строк) в прогонах 14–15 кончался до остановки SpringBoard (configd,
  wifid — половина). В 0020 теперь: SpringBoard/backboardd/launchd печатаются всегда (до 600),
  остальные — без configd/wifid/CommCenter и повторяющихся libxpc/MobileGestalt (до 300).
  Собрано: ядро `5bbd53e6…`, booter `1755a99d…`. На телефоне ещё не запускалось.

## 2026-12-20 — ночная сессия в QEMU: причина остановки SpringBoard — нет AppleMobileFileIntegrity

- Лабораторное ядро (ARMPBA8 + PL181) теперь получает те же правки userland iOS 6, что и телефон
  (D-017): 0012 (XML createOffscreen, SystemPowerProfileOverrideDict), 0016–0021, 0024; DeviceTree
  лаборатории представляется как N90AP (`build-lab-booter.sh`). SD — копия образа телефона
  `galaxys-sd-ios6.img`, дополненная до 4 GiB, `rd=disk0s2`.
- **Запущено в QEMU** (лог `qemu-hd2-20261220-022020.log`, без новых правок): эхо `galaxys asl:`
  показало у backboardd:
  `Unable to get entitlements for client task. Error: ... Mach error -536870208 (iokit/common) no such device`
  и `Entitlement com.apple.backboard.client required to use _BKCheckInXXSystemAppIsWaiting`, затем
  `BKSystemAppSentinel` и `(com.apple.SpringBoard) Stopping job...` — тот же сценарий, что на телефоне.
- Причина по коду Security 10B329: `SecTaskCopyValueForEntitlement` → `SecTaskLoadEntitlements`
  открывает `IOServiceMatching("AppleMobileFileIntegrity")` и зовёт `IOConnectCallMethod`
  (selector 0 — pid скаляром, selector 1 — audit token 32 байта; ответ — XML до 4096 байт).
  Сервиса нет → `kIOReturnNoDevice` (0xe00002c0) → SpringBoard не проходит check-in.
- Патч `0025-galaxys-amfi-entitlements.patch` (`work/galaxys/GalaxySAMFI.cpp`): минимальный
  `AppleMobileFileIntegrity` — отдаёт entitlements из подписи, уже загруженной ядром
  (`cs_entitlements_blob_get`), без проверки и политики.
- **Запущено в QEMU** (лог `qemu-hd2-20261220-024631.log`): `galaxys amfi: sel 1 pid 72 (SpringBoard)
  -> 3900 bytes`, ошибок entitlement больше нет, **SpringBoard не останавливается** (за 40 мин ни
  одного `Stopping job`), пишет `lockdown says the device is: [Unactivated]`; backboardd шлёт
  iOS 6 SwapEnd: `galaxys swap6: transaction=1..4 layer0 surface=1 ... -> 0` (кадры через 0024).
  Миграция данных (DataMigration) в QEMU идёт ~260 с при каждом запуске на чистой копии.
- Попутно: `*.patch` хранились в git с eol=lf, а 0012 содержит CRLF-хунки для `AppleARMPE.cpp` —
  из свежего клона 0012 не наложился бы. 0012 и 0025 помечены `-text` в `.gitattributes`.
- Собрано для телефона: ядро `d89e1ddc…`, booter `4350bcd7…` (`card/galaxys/booter.bin`) — с 0025.
  На телефоне ещё не запускалось.
- Не работает / дальше: снимок экрана QEMU (монитор `MON=` в `run-lab-qemu.sh`,
  `tools/lab-screendump.sh`), CommCenterClassic перезапускается по кругу (нет baseband).

## 2026-12-20 — QEMU: почему нет картинки при живом SpringBoard — SpringBoard ждёт lsd, lsd ждёт installd

- Снимок экрана QEMU (`MON=` + `tools/lab-screendump.sh`): весь прогон на экране консоль ядра.
  backboardd отдаёт кадры (SwapEnd 1–4, слой 0 = поверхность 1, т. е. сам PL111; программный
  рендерер CA рисует прямо в неё), но рисовать нечего — SpringBoard не дошёл до UI.
- Патч `0026-galaxys-user-stack-sampler.patch`: boot-arg `galaxys_sample=<сек>`
  (+ `galaxys_sample_name=<префикс>`) — раз в N секунд печатает pc/lr и цепочку r7 потоков
  SpringBoard/backboardd. Символизация по общему кэшу — скрипт в scratchpad (сдвиг кэша берётся
  из строки `shared_region map ... slide=`).
- **Запущено в QEMU** (`docs/logs/qemu-ios6-sampler-springboard.log`): главный поток SpringBoard
  40 мин стоит в `-[SBApplicationController init] → _loadApplications:… → MobileCoreServices →
  mach_msg` (ждёт ответа lsd). Второй поток — в `MobileInstallation → MOXPCTransportReceiveMessage`.
- **Запущено в QEMU** (`docs/logs/qemu-ios6-sampler-lsd.log`): lsd пишет «LaunchServices: Seeding
  database» и навсегда засыпает в `MobileCoreServices → MobileInstallationLookup →
  MOXPCTransportReceiveMessage → pthread_cond_wait` (трасса LSCV: один cvwait, ни одного signal) —
  ответ installd на Lookup так и не приходит. installd к этому моменту уже сохранил карты
  приложений. Попутно у installd: `Could not set protection class … Inappropriate ioctl for device`
  (HFS без классов защиты), `Policy not found` (sandbox), `Unexpected AppleKeyStore error`.
- **Запущено в QEMU** (`docs/logs/qemu-ios6-sampler-installd.log`): installd в это время стоит в
  своём обработчике запроса (цикл `CFArrayApplyFunction` по приложениям → MobileCoreServices →
  `mach_msg` к lsd). Получается взаимная блокировка: installd синхронно ждёт lsd, lsd (запущенный
  по требованию этим же сообщением) при «Seeding database» синхронно ждёт `MobileInstallationLookup`
  от installd; у installd всего три потока (main, kevent-менеджер dispatch, заблокированный
  рабочий) — нового рабочего потока для запроса lsd workqueue не создаёт.
  Гипотеза: на iPhone запрос lsd обслужил бы второй рабочий поток (workqueue добавляет поток, когда
  активный блокируется); у нас этого не происходит. Патч `0027-galaxys-workqueue-trace.patch`
  (`galaxys_wqtrace=<имя>`) — трасса запросов потоков и решения таймера workqueue.
- **Запущено в QEMU** (`docs/logs/qemu-ios6-second-boot.log`): вторая загрузка с тем же /var не
  помогает — installd: `check_stale_maps: /Applications appears stale`, снова перестройка, lsd
  снова «Seeding database», SpringBoard снова ждёт. Трасса 0027 (`qemu-ios6-wqtrace-installd.log`):
  после одного решения таймера «busy» новых запросов/решений нет. Причина пока не доказана.
- Для телефона собрано: ядро `a30dfa92…`, booter `4883a820…` (0025 AMFI + 0026 сэмплер, выключен
  без boot-arg). На телефоне не запускалось. Итог ночи — `docs/REPORT-2026-12-20.md`.

## 2026-12-20 (утро) — блокировка installd ↔ lsd: часы 1970 и таймер workqueue

- Гостевые часы стоят на 1970 (нет драйвера RTC): файлы в /var с датой 1970, `/Applications` —
  2013 → installd на каждой загрузке `check_stale_maps: /Applications appears stale`.
  Патч 0028 (D-018): календарь не раньше даты сборки ядра (или `galaxys_time=`).
  **Запущено в QEMU** (`qemu-hd2-20261220-060549`, вторая загрузка): `appears stale` больше нет,
  но lsd всё равно навсегда ждёт `MobileInstallationLookup` — блокировка не только из-за перестройки.
- Трасса 0027: у installd оба рабочих потока заблокированы (`active 0`, `sched 2`), запрос
  `req 1` висит; таймер workqueue видит «поток только что заблокировался» (окно 200 мкс),
  поток не добавляет, перевзводится — и больше ни разу не срабатывает. Патч 0029 (D-019): при
  отсутствии активных потоков таймер добавляет поток сразу, не дожидаясь окна. Проверяется.

## 2026-12-20 (день) — блокировка lsd ↔ installd снята: MACH_PORT_TEMPOWNER

- Расширил 0029: 4 одновременных constrained-воркера на одноядерной плате и создание воркера прямо
  в `workqueue_run_nextreq`, а не через таймер (таймер на этой плате после перевзвода не
  срабатывает). **Запущено в QEMU**: у installd и lsd появились свободные потоки, но lsd всё равно
  висел в `MobileInstallationLookup`, значит причина была не в этом.
- 0030 (диагностика, `galaxys_msgtrace=<имя>`): трасса mach_msg-отправок/приёмов процесса с кодом
  возврата MIG. Показала: lsd делает `bootstrap_look_up2` для installd (успешно), потом
  `mach_port_set_attributes` с flavor 4 (`MACH_PORT_TEMPOWNER`) → `KERN_INVALID_ARGUMENT`
  (xnu-2050 его не знает), libxpc пишет `Bug: 10B329: libxpc.dylib + 8339` и сообщение в installd
  не отправляет; MobileInstallation ждёт ответа вечно. Фильтр asl глушил строки `Bug:`, поэтому
  это не было видно раньше; для lsd фильтр снят.
- 0031 (D-020): `mach_port_set_attributes` принимает TEMPOWNER/IMPORTANCE_RECEIVER для валидного
  receive-права и возвращает успех.
- **Запущено на телефоне** (бутер `d86257dd…`, лог `docs/hw/logs/phone-ios6-tempowner-black.log`):
  lsd отправил XPC в installd, получил ответ (`LSCV RETURN`), seeding пошёл; SpringBoard прошёл
  `_loadApplications`, создал offscreen-поверхность id 2, swap 1–7 на surface 1, с 8-го —
  layer0 surface=0 (`e00002f0` = NotFound, слой выключен). На экране чёрный цвет.
- Не работает: через ~40 с launchd падает (`EXC_BAD_ACCESS` на 0x000f7000 — чтение за конец региона
  0xf4000–0xf7000, похоже на прошлый случай syslogd с буфером лога launchd), система уходит в
  reboot и на размонтировании паникует `Objects with slid pages not allowed`
  (memory_object.c:580, msync страниц shared cache со слайдом).
- Следующий шаг: куда SpringBoard рисует после swap 8 (layer0 = 0 — может, контент в слоях 1–2 или
  в offscreen id 2); падение launchd; пропускать slid-страницы при msync.
- 0032: при reboot не паниковать на msync slid-объекта shared cache (возвращать «нечего писать»);
  полный дамп SwapEnd, когда слой 0 выключен (до 4 раз). **Собрано**, телефонный бутер `b0ba34ed…`,
  на телефоне ещё не запускалось.
- Лог телефона, вторая загрузка, но ещё со старым бутером `d86257dd…` (ядро 07:42 UTC, без 0032):
  `docs/hw/logs/phone-ios6-second-boot-old-booter.log`. Seeding нет (база LS уже есть), `Bug:
  libxpc` нет, SpringBoard работает; swap 1–7 на surface 1, с 8-го layer0 = 0 → чёрный экран.
  Лог обрывается на mDNSResponder (до падения launchd). Есть ранний сбой syslogd (NULL, 0x0).
  QEMU-логи: `qemu-ios6-wq4-lsd-still-waits.log` (0029 с 4 воркерами, lsd ещё ждёт),
  снимок экрана QEMU с 0031 `qemu-ios6-screen-tempowner.png`. Владелец поставил бутер `b0ba34ed…`.
- **Запущено на телефоне**, бутер `b0ba34ed…` (0032), лог `docs/hw/logs/phone-ios6-0032-reboot.log`:
  - паники `slid pages` при reboot больше нет (`syncing disks... done`);
  - дамп SwapEnd: swap 1–7 — layer0 = surface 1 (default), rect 640×960; с 8-го весь слой 0
    обнулён (surface 0, rect 0), слои 1–2 тоже 0, затем `vsync disabled`. Раскладку ответа
    IOSurface проверил по 10B329 IOSurface.framework (ID +24 = wire info[4], alloc/width/height
    +28/+32/+36, base = [+8] + [+44]) — совпадает, так что ID поверхности 2 читается верно. Похоже,
    backboardd/CA сам гасит дисплей (слой выкл. + vsync выкл.), а не теряет поверхность;
  - падение launchd воспроизводится: `EXC_BAD_ACCESS` на конце 3-страничного региона
    (0x1e7000–0x1ea000), memmove в libsystem, цепочка кадров та же, что в первом логе (слайд
    launchd 0xe1000); по кадрам — в обработчике bootstrap look_up2 (рядом `sandbox_check`). После
    этого launchd → reboot, телефон перезагружается сам.
- 0033 (диагностика падения launchd): при user data abort — 64 слова стека от sp и 64 слова перед
  адресом сбоя; лог OOL-приёмов launchd от 2 КиБ (адрес/размер). Цепочке r7 не доверяю: по ней
  memmove вызвана из листовой функции. **Собрано**, телефонный бутер `52e6cc7a…`.
- Место падения launchd найдено статически (база образа: frames − 0xa000 ложатся ровно на адреса
  возврата): xpc_pipe_try_receive → MIG-демукс → обработчик `log_drain` (0x18314). Он делает
  `mig_allocate(logmsg_queue_sz)` и копирует туда очередь сообщений лога по `obj_sz` (+0x48) каждого,
  вычитая его из счётчика. Запись уходит за конец буфера (dfsr 0x807, назначение 0x1e9fa8 у конца
  3 страниц) — сумма `obj_sz` больше счётчика. `logmsg_add` (0x18020–0x1811c): obj_sz =
  (strlen msg+from+about+session + 0x5b) & ~7, calloc, `sz += obj_sz` без блокировки. Гипотеза:
  гонка `+=` между потоками launchd или порча кучи; та же несогласованность объясняет прежние
  падения syslogd на разборе этого буфера. Ждём лог с 0033 (дамп стека/данных).
- **Запущено на телефоне** с 0033 (лог `docs/hw/logs/phone-ios6-0033-launchd-diag.log`): буфер
  `log_drain` теперь 0x10c000–0x1c7000 (~765 КиБ — очередь лога launchd огромна), запись снова за
  конец. Данные перед адресом сбоя — сплошь `Bug: 10B329: launchd + 16783 [...]: 0x3`. launchd+16783 =
  0x518f: поток kqueue-demand (функция 0x5140) в цикле `select(kq+1, {kq}, 0, 0, NULL)`: при 1 шлёт
  главному потоку MIG 137000 (0x1e30) и ждёт ответ; любое другое значение (результат select, errno
  или код ответа) пишет через os_assumes. Значит, этот цикл крутится вхолостую со значением 3, лог
  растёт без конца, а `+=` счётчика очереди из двух потоков без блокировки рано или поздно
  расходится с суммой `obj_sz` → переполнение в `log_drain` → launchd (pid 1) падает → reboot.
- 0034 (диагностика): для launchd печатать select() с результатом ≠ 1 или ошибкой и ненулевой код
  ответа 137100. **Собрано**, бутер `3d338e75…`.
- **Запущено на телефоне** с 0034 (лог `docs/hw/logs/phone-ios6-0034-select-trace.log`): select()
  в launchd с nd=4 (только fd 3) возвращает 2–4: во входном fd_set (ibits) мусор
  (`d9e6edcd`, `ffffffff`, `276fc72e`), а должно быть `00000008`. launchd обнуляет fd_set регистром
  q4 (d8/d9), который выставляет один раз до цикла, — значит, ядро портит VFP/NEON-регистры потока.
  Ядро само NEON не использует (проверено дизассемблером). Ленивое переключение VFP сохраняет
  регистры только у потока с `vfp_enable` и включает VFP по undefined-trap; если `FPEXC.EN` уже
  установлен загрузчиком, trap не бывает, никто не помечен и не сохраняется — все потоки делят
  d0–d31. В QEMU FPEXC после сброса 0, поэтому там этого нет.
- 0035 (D-021): `init_vfp` сбрасывает FPEXC; при переключении с потока без живого VFP-состояния
  VFP выключается; загрузка+пометка в trap — с выключенными прерываниями. **Собрано**, телефонный
  бутер `e04bd5f5…`, на телефоне ещё не запускалось.
- Владелец: с бутером `e04bd5f5…` (0035) самопроизвольной перезагрузки больше нет, экран
  по-прежнему чёрный (**запущено на телефоне**, лог не присылался).
- 0036 (диагностика): если SwapEnd выключает слой 0, ядро копирует последнюю разблокированную
  offscreen-поверхность 640×960 BGRA (обычно id 2) в основной framebuffer и показывает её; в логе
  `swap6 ... -> 1002`. Цель — увидеть, что SpringBoard реально нарисовал. **Собрано**, бутер
  `1cdfcfbc…`.
- Лог с 0035 (`docs/hw/logs/phone-ios6-0035-vfp.log`): строк `galaxys select:` ноль (select в launchd
  возвращает 1), падения launchd и перезагрузки нет. Из пользовательских сбоев остался только fud.
  Экран: swap 8+ всё так же layer0 = 0.
- **Запущено на телефоне** с 0036 (лог `docs/hw/logs/phone-ios6-0036-show-drawn.log`): обход
  срабатывает (`swap6 ... -> 1002`, поверхность 2 копируется и показывается на каждом swap с 8-го),
  экран при этом чёрный — значит, в поверхности 2 чёрная картинка (или копирование не доходит до
  FIMD). 0037 (диагностика): статистика пикселей (непустые в строках 100/300/480/700/900, центр) для
  показанной поверхности 2 и для основного framebuffer на swap 1–7. **Собрано**, бутер `54386170…`.
- **Запущено на телефоне** с 0037 (лог `docs/hw/logs/phone-ios6-0037-pixels.log`): основной
  framebuffer на swap 1–7 сплошь `00000000` (в него не рисовали), поверхность 2 на swap 8+ сплошь
  `ff000000` (непрозрачный чёрный). Показ работает, SpringBoard реально рисует чёрный фон. В логе
  `lockdown says the device is: [Unactivated]`; Setup.app (в rootfs есть) не запускается — за всю
  загрузку ни одного UIKit-приложения. Приложения запускает backboardd через launch_msg SubmitJob
  (`UIKitApplication:`), SpringBoard просит через BKSWorkspace. QEMU ведёт себя так же.
- 0038 (диагностика): на 1/2/5/10/20/40-м SwapEnd с выключенным слоем 0 ядро печатает потоки
  SpringBoard и backboardd (`galaxys sample 10NN:`). **Собрано** (лаб и телефон, бутер `ea72bbcf…`).
- **Запущено в QEMU** с 0038 (`docs/logs/qemu-ios6-blank-swap-samples.log`): главный поток SpringBoard
  навсегда в `-[SpringBoard applicationDidFinishLaunching:]` → `-[SBUIController init]` →
  `[UIApp setStatusBarStyle:]` → `UIStatusBar _setStyle:` → `+[UIStatusBarServer
  getGlowAnimationStateForStyle:]` → синхронный MIG 33014 на `com.apple.UIKit.statusbarserver`.
  SpringBoard так и не заканчивает старт — отсюда чёрное окно-подложка, ни экрана блокировки, ни Setup.
- 0039 (`docs/logs/qemu-ios6-statusbar-trace.log`): порт сервера принадлежит самому SpringBoard
  (поток `UIStatusBarServerThread`, его поднимает `-[SBAlertItemsController init]`), предыдущие
  запросы 33000/33011/33012/33014/33015 обслужены, последний 33014 без ответа. В снимках поток
  сервера стоит runnable (st 4) внутри отправки ответа `mach_msg` (AppSupport MIG-демультиплексор).
  Гипотеза: голодание по CPU или зацикливание в ядре при отправке ответа.
- 0040 (диагностика): в снимках приоритет потоков, список runnable-потоков и топ по CPU-времени.
  **Собрано** (лаб), запуск в QEMU идёт.
- Ускорение QEMU: мигрированный образ починен на хосте `fsck.hfsplus` → `q-clean.img` (оба тома
  unmounted-clean); каждый прогон — одноразовый qcow2-оверлей (`SDFMT=qcow2` в `run-lab-qemu.sh`),
  iOS делает только `QUICKCHECK ONLY; FILESYSTEM CLEAN`, без миграции. До SpringBoard ~20 мин.
- **Запущено в QEMU** с 0040/0041 (`docs/logs/qemu-ios6-cpu-samples.log`, `qemu-ios6-runnable-wait.log`):
  потоковые таймеры на этом порту не ведутся (у всех ≈ uptime). По `last_run_time`: launchd и
  главный поток SpringBoard стоят runnable ≥ 0,5 с, CPU у потока backboardd p54 и у «разогнанных»
  до p4 потоков (installd, securityd, mDNSResponder, libxpc в SpringBoard); часть в dyld —
  свежезапущенные. Отдельного «фантомного» processor_t нет (`ml_processor_register` для galaxys
  ничего не отдаёт, `processor_start(NULL)` → KERN_INVALID_ARGUMENT).
- 0042/0043 (`docs/logs/qemu-ios6-exit-trace.log`): за загрузку mDNSResponder запущен 16 раз,
  imagent/itunesstored 11, securityd 9. securityd/imagent/itunesstored умирают по SIGSYS (12),
  mDNSResponder выходит с 71 после `sandbox_init error Policy not found`, и в логе
  `proc: table is full`. Причина последнего: MASTER.arm собран с maxusers 2 → maxproc 52,
  maxprocperuid 26 (масштабирование только для LP64).
- 0044 (D-022): maxproc 512, maxprocperuid 341. **Собрано** (лаб), прогон в QEMU идёт.
- **Запущено в QEMU** с 0044 (`docs/logs/qemu-ios6-maxproc.log`): `proc: table is full` больше нет.
  SIGSYS — вызовы iOS 6, которых нет в дереве 10.8 (оно кончается на 439): 441 `guarded_open_np`
  (imagent, itunesstored, securityd, locationd, CommCenterClassic, awdd), 440 `memorystatus_control`
  (ReportCrash).
- 0045 (D-023): 440 — успешный no-op, 441/442 — обычные open/close без fd-guard, 444 — успех.
  **Запущено в QEMU** (`docs/logs/qemu-ios6-setup-spawned.log`): SIGSYS нет, imagent/itunesstored/
  securityd открывают и закрывают файлы; **SpringBoard закончил старт и запустил
  `/Applications/Setup.app/Setup`**. Остаются: mDNSResponder (код 71, нет sandbox-политик) и tccd
  (SIGABRT) в перезапусках. Телефонный бутер собран: `5741f5fa…`, на телефоне не запускался.
- **Запущено в QEMU** (`docs/logs/qemu-ios6-setup-watchdog.log`): Setup.app запускается, но
  backboardd: `com.apple.purplebuddy failed to launch in time` → crash report → Setup убит SIGKILL;
  экран через 1 и 2 мин после запуска Setup чёрный. В эмуляции запуск приложения не укладывается в
  сторожевой таймер backboardd; на телефоне (нативный A8) может уложиться — нужен прогон на телефоне.
  Фон: mDNSResponder (71) и tccd (SIGABRT) перезапускаются каждые ~10 с.
- 0046 (диагностика): каждый SIGKILL печатается (`galaxys sigkill`), при убийстве другого процесса —
  снимок потоков. **Запущено в QEMU**: в момент убийства Setup заблокирован (backboardd уже
  приостановил его для crash report); снимок при запуске — Setup в dyld, приоритет упал до p16.
- tccd (`sandbox_init: %s` → abort) и mDNSResponder (выход 71) умирают из-за отсутствия политики
  Sandbox. 0047 (D-024): заглушка `__mac_syscall("Sandbox")`. Первая версия возвращала успех
  без записи результата `sandbox_check` — launchd читал мусор и вставал после launchctl; исправлено
  (2 → *result = 0, 5 → токен, 6 → handle).
- Образ QEMU `q-nowd.img`: копия `q-clean.img` с `BKNoWatchdogs = true` в
  `/var/mobile/Library/Preferences/com.apple.backboardd.plist` (CFPreferences backboardd;
  `-[... _shouldWatchdog]` проверяет этот ключ).
- **Запущено в QEMU** с 0044–0047 и без сторожевого таймера (`docs/logs/qemu-ios6-sandbox-stub.log`):
  перезапусков tccd/mDNSResponder нет, транзакций отрисовки 36 (было 16). Setup дошёл до главного
  цикла UIKit и ждёт SpringBoard (`SBAppWillOrderInContext`); в фоне запущены MobilePhone и
  MobileMail. Затем таймауты fence CoreAnimation (SpringBoard ↔ backboardd, `10004003`),
  `updates deferred for too long`, SpringBoard убит SIGKILL (кем — не попало в лимит снимков),
  Setup снят launchd. Новые падения: accountsd (переход на 0 из CoreData), повторяется.
  Экран QEMU чёрный. Вывод: в QEMU дальше упираемся в скорость эмуляции (таймауты IPC).
- Телефонный бутер с 0044–0047 **собран**: `19aa05b5…`, на телефоне не запускался.

## 2026-12-20 — **Запущено на телефоне: первый экран iOS 6 (Setup.app)**
- Бутер `19aa05b5…` (0044–0047). На экране телефона — Setup.app: «iPhone», ползунок разблокировки,
  статус-бар «Searching…»; моргающий квадрат справа вверху — индикатор тиков ядра (D-007), не iOS. Фото: `docs/hw/logs/phone-ios6-0047-setup-screen.jpg`.
- Видимые дефекты: полоса ползунка залита голубым, нет надписи «slide to set up» (текст/текстура
  трека), Касание не проверялось. Лог — ждём от владельца.
- Лог телефона (`docs/hw/logs/phone-ios6-0047-setup.log`, ядро от 20.12 13:31, бутер `19aa05b5…`):
  первый Setup убит сторожевым таймером backboardd (`purplebuddy failed to launch in time`,
  `galaxys sigkill … backboardd -> Setup`), второй запуск успел — его и видно на фото. MobileMail
  в фоне тоже убит таймером. accountsd по-прежнему падает (pc=0, вызов из CoreData) каждые ~10 с.
- Тачскрина нет: для galaxys нет HID-драйвера (MXT224 на I²C2 — задача M9.1). Батарея красная:
  нет `IOPMPowerSource` / gas gauge (`could not find IOPMPowerSource`, `Unable to look up battery
  voltage`) — M9.4. Следующий шаг: драйвер тача MXT224 (M9.1).
- M9.1, патч 0048 (D-025): драйвер тача `GalaxySTouch.cpp` — опрос I²C2 (0xE1A00000, GPD1-4/5),
  mXT224 @0x4a, TOUCH_EN GPJ1-3, CHG GPJ0-5; таблица объектов, T7 (если deep sleep — free run),
  T9 (включение, диапазоны), сообщения T5 раз в 10 мс при CHG=0. Одно касание → `IOHIDEventService`
  с очередью IOHIDLib в формате iOS 6 (сверено с `_queueEventSourceCallback` IOHIDLib и
  `_IOHIDEventCreateWithData` IOKit 6.1.3: заголовок 16 байт, база события 24 байта с timestamp;
  QEMU-драйвер пишет формат iOS 7). **Собрано** (телефон `1a8cea68…`, лаб тоже собирается);
  на телефоне не запускалось. В логе: `[galaxys-touch]`.
- **Запущено на телефоне** с 0048 (`docs/hw/logs/phone-ios6-0048-touch.log`): тач работает на
  уровне железа — mXT224 найден (family 80, v1.6, 17 объектов, T9 ctrl 8b orient 01, диапазон 1023),
  касания приходят с осмысленными координатами (лев. верх ≈80,58; прав. низ ≈985,945, свайп по
  ползунку). backboardd (pid 39) открыл сервис, отобразил очередь, зарегистрировал порт — но очередь
  не разбирается: после ~17 касаний `HID queue full`. Реакции на экране нет.
- По IOHIDLib: `_queueEventSourceCallback` — peek → dispatch → dequeue, поэтому голова очереди стоит
  и если колбэк не вызывается, и если он завис в первом dispatch. В 0048 добавлена диагностика:
  движение головы очереди, дамп первого пакета, снимок потоков SpringBoard/backboardd при
  переполнении. **Собрано**: бутер `13300300…`.

### 2026-12-20 — батарея (0049, D-026)
- Телефон сел во время теста тача, лог RAM пустой (весь файл `FF`). Диагностический бутер 0048b
  (`13300300…`) ещё не проверен.
- 0049: `GalaxySBattery.cpp` — IOPMPowerSource из MAX17040 (процент, напряжение) и MAX8998 STATUS2
  (зарядное подключено / заряжается / заряжен). Шины и регистры — из `s5pv210-aries.dtsi` и драйверов
  U-Boot aries (`battery-max17040.c`, `charger-max8998.c`). Ключи, которые читают SpringBoard и powerd, —
  из строк их бинарников. **Собрано**: бутер `34fd11ba…` (там же диагностика тача 0048b). На телефоне
  не запускалось. Лог ожидается с метками `[galaxys-battery]`.
- Экран Setup пропадает (вопрос владельца): в логе 0048 `galaxys sigkill: backboardd[39] -> Setup[102]`.
  Это сторож запуска приложений backboardd. SpringBoard запускает Setup повторно (Setup[115] живёт до
  конца лога). D-027: `make-sdcard.sh` кладёт `BKNoWatchdogs = true` в настройки backboardd на p3.
  **Собрано**: `local/flash/sdcard-ios6/galaxys-sd-ios6.img` `d68c8bdf…` (бутер `34fd11ba…`).
  Проверено чтением p3 из образа: plist на месте (501:501, 644), fsck OK. На телефоне не запускалось.
- **Запущено на телефоне**: новый SD-образ `d68c8bdf…` с бутером `34fd11ba…` (`docs/hw/logs/phone-ios6-0049-nowd.log`).
  - Батарея (0049) работает: MAX17040 найден (версия 0002), 15 → 19 %, 3,80–3,88 В; MAX8998 STATUS2 `2c` —
    внешнее питание, идёт зарядка.
  - Тач: backboardd теперь разбирает очередь — `HID reader head 0 -> 424 …`, голова догоняет хвост
    после каждого касания; дамп первого пакета совпадает с форматом iOS 6.
  - Setup не появился: образ со свежим `/private/var`, поэтому первый запуск после «восстановления».
    backboardd вызвал `DMPerformMigration`, DataMigrator (pid 92) запущен и к концу лога (~315 с
    работы, тик 1 кГц) не завершился. Отрисовка остановилась после первого кадра (1 транзакция swap).
    На старой карте миграция когда-то уже прошла, поэтому в логах 0047/0048 её нет.
  - Следующий шаг: первая загрузка без перезагрузки 20–30 мин, пока миграция не закончится.
- 0050: пока iOS не нарисовала хотя бы один нечёрный кадр, кадры не копируются на панель (iOS получает
  «показано»), и текстовая консоль ядра продолжает рисоваться. Раньше пустой первый кадр backboardd
  закрывал консоль, и во время миграции экран был просто чёрным. **Собрано**: бутер `c1c5a51c…`,
  на телефоне не запускалось.
- Владелец: через 20 мин после загрузки нового образа экран всё ещё чёрный, квадрат-пульс мигает.
- **Запущено на телефоне** (бутер `34fd11ba…`, ~18 мин, `docs/hw/logs/phone-ios6-0049-migration.log`):
  DataMigrator (pid 94) стартовал, AddressBook дал оценку 0 с, затем `MobileGestalt: giving up waiting
  for match` ×2 и `Unable to get AppleDiagnosticDataAccess service`. Дальше от него ничего: ни
  `Data migration complete`, ни выхода. Пересылка ASL в лог обрывается на ~2-й минуте. accountsd
  постоянно падает (pc=0); его мигратор DataMigrator «выбросил» (нет зависимого мигратора).
  SpringBoard без конца миграции Setup не запускает. В `com.apple.DataMigration.plist` QEMU только
  `Reason`. `LastSystemVersion` (строка в DataMigration.framework), похоже, пишется по окончании.
- `build-booter-sdcard.sh`: `GALAXYS_EXTRA_BOOTARGS` дописывается к аргументам. Диагностический бутер
  с `galaxys_sample=120 galaxys_sample_name=DataMigrator` (стеки потоков DataMigrator раз в 2 мин),
  ядро то же (0050): **собрано**, `b562fde4…`.
- **Запущено на телефоне** (бутер `b562fde4…`, `docs/hw/logs/phone-ios6-0050-dmsample.log`): текст ядра
  виден до первого кадра iOS (0050 работает). Стеки DataMigrator: поток DataAccess ждёт accountsd
  (`semaphore_wait` из `Accounts`), второй поток — runloop IMDPersistence. accountsd падает на `pc=0` после
  `objc_registerClassPair` в CoreData (сообщение `_PFMOClassFactoryData` новому классу; реализация
  метода взята через `class_getClassMethod` и оказалась нулевой). Батарея: опрос живой, при
  отключении USB STATUS2 `2c` → `00`, 61 → 58 %.
- Сначала по ошибке положил `LastSystemVersion` в `com.apple.DataMigration.plist`: этот ключ
  принадлежит DataAccess. Настоящая отметка — `BKDataMigratorLastSystemVersion` в настройках backboardd
  (найдена в коде backboardd по ссылкам на CFString). D-028. **Собрано**: образ `09b97be3…` (бутер
  `b562fde4…`), в p3 проверено: `{'BKDataMigratorLastSystemVersion': '10B329', 'BKNoWatchdogs': True}`.
- **Запущено на телефоне** с образом `09b97be3…` (`docs/hw/logs/phone-ios6-0050-sbloop.log`): миграции нет
  (отметка D-028 сработала). Но SpringBoard по кругу убивает себя (`sigkill SpringBoard[N] ->
  SpringBoard[N]`, pid 73 → 102 → 105 → … каждые ~30 с) сразу после `InitializeSystemSoundPorts posting
  message to kill mediaserverd`. backboardd перезапускает его. mediaserverd[80] после `Data/Stack execution
  not permitted` висит (st 1, idle > 100 с) и звуковые порты не отдаёт. В QEMU с `BKNoWatchdogs` было то же
  (тогда «SpringBoard убит, кем — не попало»). На старой карте mediaserverd падал так же, но SpringBoard
  порты получал.
- Адреса NX-ошибок: MobileStorageMounter 0xe6000 при mach_header 0xdc000 — это начало `__DATA`
  (`__lazy_symbol`), сразу за `__symbolstub1`. mediaserverd 0x78000 при образе 0xf000–0x2e000 — вне образа.
- 0051 (диагностика): при exec-ошибке защиты печатается запись карты (диапазон, права, тег, объект) и
  pc/lr/sp/ip/r0/r1/cpsr. **Собрано**: бутер `5ab893ea…`.
- **Запущено на телефоне** с 0051 (`docs/hw/logs/phone-ios6-0051-nx.log`). Все случаи «Data/Stack execution
  not permitted» одинаковы: `pc` = последние 8–12 байт исполняемой страницы (ARM-заглушки
  `__symbolstub1` в конце `__TEXT` плагина или программы), адрес ошибки = следующая страница, `__DATA` (rw, max rwx).
  Сообщение даёт хак в `sleh_abort` (пользовательская prefetch abort): при `pc & 0xfff >= 0xff0` ядро
  заранее подгружает и следующую страницу с `VM_PROT_EXECUTE`. Для `__DATA` это отказ с сообщением, результат
  не используется, и программе это не вредит. **Это ложная тревога, а не причина падений** (прошлые гипотезы о трамплинах отменяются).
- mediaserverd сам себя убивает после записи отчёта ReportCrash (похоже на «симулированный» отчёт при
  фатальной ошибке аудио: аудиодрайвера у нас нет), следующий экземпляр висит. Гипотеза для цикла
  SpringBoard: на старой карте (0047/0048) не было источника питания, а теперь (0049) iOS видит подключённое
  зарядное. SpringBoard инициализирует системные звуки (звук подключения питания) → ждёт mediaserverd →
  через ~30 с убивает себя. Проверка — загрузка без USB-кабеля.
- Вопрос владельца: не прячет ли 0050 (консоль до первого не-чёрного кадра) интерфейс iOS? В логах 0050/0051
  есть только «black frame», строки «first frame» нет: значит, ни один кадр не прошёл проверку. Но проверка
  смотрела каждую 8-ю строку и каждый 4-й пиксель, так что редкий контент на чёрном (текст) могла пропустить,
  а число отброшенных кадров не считалось.
- 0052: проверяется каждый пиксель; первые 10 и каждый 50-й отброшенный кадр пишутся в лог с адресом
  и OR всех пикселей; `galaxys_keepcon=0` возвращает поведение до 0050 (панель отдаётся первому кадру iOS).
  **Собрано**: бутер `dc400cfa…`.
- **Запущено на телефоне** без USB-кабеля (бутер 0051 `5ab893ea…`, лог `docs/hw/logs/phone-ios6-0051-nousb.log`):
  `InitializeSystemSoundPorts` и самоубийств SpringBoard нет, после 158 чёрных кадров появился **Setup**
  («first frame … (after 158 black)»). Гипотеза о зарядном подтверждена → D-029 (0049 скрывает внешнее питание от iOS).
  Батарея 21→19 %.
- Тач на Setup: пакеты идут (down/up и движения, координаты внизу экрана, где слайдер), backboardd
  выбирает очередь до конца (head догоняет tail). Реакции на экране нет. Не знаем, перерисовывает ли iOS
  экран вообще после первого кадра: в лог попадали только 1-й и каждый 500-й present, а 500 не набиралось ни разу.
  0053: первые 60 present-ов с временем, потом каждый 100-й.
- Один бутер на всё (по просьбе владельца не собирать логи по капле): D-029 (питание скрыто), 0052 (полная
  проверка чёрных кадров), 0053 (present-ы iOS с временем), 0054 (после первых 8 касаний: mach-сообщения
  backboardd/SpringBoard/Setup за 1,5 с и семплы потоков через 300 мс, Setup добавлен в семплер), 0055 (живой лог
  на карте, D-030). **Собрано**: бутер `9e04e935…`.
- **Запущено на телефоне** с бутером `9e04e935…`, кабель подключён (`docs/hw/logs/phone-ios6-0055-bundle.log`):
  - D-029 работает: цикла SpringBoard нет, Setup появился (первый кадр на 347 с, после 185 чёрных кадров).
  - iOS перерисовывает экран: present-ы примерно 10 раз в секунду, попеременно два буфера (42e41000/41639000).
  - Живой лог: `galaxys-xnulog.bin at sector 95395 (cluster 85251, 1 sectors/cluster)`, ошибок записи нет.
    Содержимое на карте перезаписал дамп U-Boot, так что сама запись ещё не проверена.
  - **Причина нерабочего тача**: backboardd на каждое событие пишет `__IOHIDEventCreate is creating an event
    that is too small for the data of an event type of 11 (104 > 96)`. После касаний backboardd не шлёт ничего
    ни Setup, ни SpringBoard (трасса 0054: только syslogd и объекты ядра). В IOKit iOS 6
    (`IOHIDEventCreateDigitizerEvent` создаёт данные размером 0x68; смещения полей в
    `…FingerEventWithQuality`) структура дигитайзера 104 байта: поля до minorRadius совпадают с нашими,
    после них ещё два. 0048: `GalaxySDigitizer` дополнен до 104 байт. **Собрано**: бутер `5136badd…`.
- Разбор лога 0055-bundle целиком (по просьбе владельца), что можно чинить:
  - Быстро: метки времени в строках RAM-лога (сейчас хронологию не восстановить: Setup появился на 347 с, но неизвестно,
    на что ушло время); убрать устаревшие трассы (spawn trace, dyld_slide, exec_mach_imgact, vm_map_pmap_enter,
    port_context, remap, ool, statusbar, swap/pixels, amfi, ios6 syscall — примерно 1500 из 3400 строк; каждая строка ещё и рисуется
    на консоли, пока консоль держится); сообщение о префолте «Data/Stack execution» (ложная тревога).
  - Скорость загрузки: SD в PIO без DMA (CPU ждёт на каждом слове), прокрутка консоли, полная проверка fsck раздела
    var при каждой загрузке (раздел грязный после выдёргивания батареи). Сначала замерить по меткам времени.
  - Часы: дата каждый раз 2026-12-19 16:02, RTC не читается. У MAX8998 есть RTC на той же шине I2C.
  - Подсветка: `UserEventAgent: Error calling IOServiceAddInterestNotification for backlight service`; сервиса подсветки нет.
  - accountsd падает 5 раз (pc=0, CoreData `_PFMOClassFactoryData`), открыто с D-028.
  - AppleKeyStore нет: keybagd, securityd (`aes codec not initialized`, `unable to access hwaes key`), installd —
    связка ключей не работает.
  - mediaserverd без аудио (падает и висит), voiced убит; D-029 это только обходит.
  - lockdownd: устройство «Unactivated». Дальше Setup упрётся в активацию — это решать владельцу.
  - Косметика: SpringBoard не находит FolderSwitcherBG-960h-640w, NewsstandBGWoodTile, BulletinListLinen-960h-640w;
    CoreAnimation fence timeouts (вероятно, медленный CPU).
- **Запущено на телефоне** с бутером `5136badd…`, кабель подключён, батарею вынули без дампа
  (`docs/hw/logs/phone-ios6-0056-touch104.log`):
  - **Живой лог работает (D-030)**: файл на карте содержит лог этой загрузки до последнего касания.
  - Ошибка `104 > 96` исчезла; backboardd выбирает очередь сразу (head = tail после каждого пакета).
  - Слайдер не реагирует. За 1,5 с после касаний backboardd ничего не шлёт Setup, только SpringBoard (id 0, 6000101)
    и объектам ядра. Пока касание идёт, present-ов нет (кадр 18 → 19 только после отпускания).
  - CPU перегружен: в семплах runnable-потоки (`st 4`) ждут 0,3–1,3 с, приоритеты timeshare упали до 4
    (база 31) у backboardd, SpringBoard, Setup, configd, launchd, misd.
  - SpringBoard снова убил себя после `InitializeSystemSoundPorts` (уже после касаний): mediaserverd висит. Setup
    вышел вместе с ним. Звук становится блокером.
- Следующий бутер (пункты 1–4 разбора): 0056 — метки времени `[сек.мс]` в каждой строке RAM-лога, устаревшие трассы не
  пишутся (`galaxys_logall=1` пишет всё); 0057 — ASL целиком (экранированные скобки, 300 символов, mediaserverd
  всегда); 0058 — каждые 10 с доля CPU по процессам, idle и ядро (`galaxys_top=0` выключает); 0049 — чтение RTC
  MAX8998 при старте и через 20/40/60 с (только чтение). **Собрано**: бутер `754a3445…`.

## 2026-12-20 — лог 0058 (бутер `754a3445…`): время загрузки, тач, звук
- **Запущено на телефоне**, лог с карты после вынимания батареи (`docs/hw/logs/phone-ios6-0058-top.log`). Метки времени
  работают. Время по этапам: BSD root 12 с → launchd 22 с → fsck 24–61 с (`QUICKCHECK ONLY; FILESYSTEM DIRTY`, затем полная
  проверка, ~37 с; том грязный после каждого вынимания батареи) → backboardd 79 с → SpringBoard 108 с → Setup 258 с →
  первый кадр 357 с.
- RTC MAX8998 читается и идёт (+20 с за 20 с), но стоит на 2005-01-01: время не установлено. iOS берёт правильную дату
  откуда-то ещё (ASL пишет 2026-12-19).
- **Отчёт CPU (0058) неверен**: проценты больше 100. Таймеры потоков в этом ARM-порте не останавливаются, пока поток
  заблокирован. 0058 переделан на `computation_metered` из thread_dispatch; idle = интервал минус занятое.
- **Фильтр 0056 не сработал**: строки из printf начинаются с `\r`, и префиксы не совпадают. Исправлено: `\r` не попадает
  в буфер строки.
- 0054 больше не тратит 40 строк на сообщения объектам ядра (`kot != 0`).
- Тач: 4 фронта (363–372 с). backboardd по-прежнему не шлёт ничего ни Setup, ни SpringBoard (только себе, id 40001).
  SpringBoard шлёт backboardd id 40002 (620/872 байта). Пока палец на экране, present-ов нет (кадр 57 → 58: 1,6 с).
  backboardd в ASL: `CoreAnimation: timed out fence`, `updates deferred for too long` — рендер-сервер голодает.
- Звук: полный текст ASL mediaserverd — `VirtualAudio_PlugIn.cpp[725]: HALIsInitingOrExitingListener(): CAException
  thrown: nort` (не готов HAL, аудиоустройства нет). Через ~45–120 с mediaserverd сам себе шлёт SIGKILL
  (`sigkill 2000: mediaserverd[N] -> mediaserverd[N]`), launchd перезапускает: 4 цикла за загрузку.
- **Собрано**: бутер `68e736d1…` (0054 без kot, 0056 с `\r`, 0058 на computation_metered).

## 2026-12-20 — лог 0058b (бутер `68e736d1…`): CPU простаивает, тач не уходит к Setup; 0059
- **Запущено на телефоне** (`docs/hw/logs/phone-ios6-0058b-top.log`). Исправленный отчёт CPU: после fsck процессор
  простаивает на **90–99 %** (fsck_hfs 98 % — 41–51 с). Загрузка медленная не из-за CPU, а из-за ожиданий: SpringBoard
  89 с → Setup 197 с → первый кадр 265 с при почти пустом процессоре. Прошлая «перегрузка» была артефактом счёта.
- Фильтр строк сработал (лог 1719 строк вместо 3154). Вывод кадров во время касаний не останавливался.
- Тач: 6 фронтов. backboardd шлёт SpringBoard только `id 0 size 28` и `id 40002 size 28`; SpringBoard шлёт backboardd
  40002/40201 (CoreAnimation, рендер-сервер в iOS 6 живёт в backboardd). Setup ничего не получает; главный поток Setup
  ждёт в run loop (кратко был в `semaphore_wait` внутри PersistentConnection). Адреса стека переводятся инструментом
  `dscwho.py` с учётом slide общего кэша (`shared_region map ... slide=`).
- Разбор backboardd (статический, `apple/bins/backboardd`): `BKSendGSEvent` отправляет события в порт SpringBoard
  (`GSGetPurpleSystemAppPort`), если `backlight factor` == 0 или < 1 (`_isDisplayBacklightOff`, глобальный float);
  фактор ставит SpringBoard через MIG BKHIDXX (6000000 SetBacklightFactorPending, 6000001 ...WithFadeDuration).
  У backboardd есть свои категории NSLog в массиве `BackBoardLogging` настроек com.apple.backboardd: touch,
  backlight, display, workspace, keyboard, button, prox, multitouch-plugin.
- **0059** (собрано): ядро сразу после запуска backboardd переписывает
  `/private/var/mobile/Library/Preferences/com.apple.backboardd.plist` (BKNoWatchdogs + BackBoardLogging), так что
  карту перешивать не нужно; `galaxys_bklog=0` выключает. Плюс лог всех BKHIDXX-запросов за загрузку с первыми
  словами тела (фактор подсветки). Бутер `677b853f…`.

## 2026-12-20 — лог 0059 (бутер `677b853f…`): Setup не появился, моя ошибка в 0059
- **Запущено на телефоне** (`docs/hw/logs/phone-ios6-0059-bklog.log`): ядро записало настройки backboardd (446 байт,
  err 0). Но backboardd пишет `DMPerformMigration ... System build version changed from (null) to 10B329` и запускает
  DataMigrator; тот висит до конца лога (544 с), SpringBoard не получает разрешения стартовать, Setup не появился.
  Причина: перезапись файла стёрла ключ `BKDataMigratorLastSystemVersion`, который backboardd хранит там же.
  CPU всё время простаивает (99 %); accountsd падает и перезапускается, как и раньше.
- Исправлено: в записываемый plist добавлен `BKDataMigratorLastSystemVersion = 10B329`. **Собрано**: бутер
  `12169144…`. Файл на карте сейчас без ключа; следующая загрузка с новым бутером перепишет его.

## 2026-12-20 — лог 0059b (бутер `12169144…`): kernel panic, текст паники потерян; 0060
- **Запущено на телефоне**: владелец увидел kernel panic. Файл живого лога (`docs/hw/logs/phone-ios6-0059b-panic.log`)
  заканчивается на 111,6 с: сброс идёт по таймеру раз в 5 с, после паники таймер не срабатывает, а батарею вынули,
  и RAM-лог пропал. В последних крошках lockdownd (pid 58, создаёт ключи активации) часто переключается с потоком
  ядра. Записанный plist теперь 515 байт, DataMigrator больше не запускался. Причина паники неизвестна.
- **0060** (собрано): Debugger() после бэктрейса один раз вызывает `galaxys_panic_flush`. Драйвер SD опрашиваемый
  (IODelay), так что пишет файл лога прямо из паники; если паника пришла посреди передачи, сначала сброс линий
  CMD/DAT и CMD12. Бутер `f3507603…`.

## 2026-12-20 (ночь) — спам от отсутствующего железа: 0061 monotonicclock, 0062 syscfg + no-sdio, 0063 accountsd
- Задача владельца на ночь: чинить ошибки железа, которые спамят в логах, проверять в QEMU.
- Разбор логов 0058b/0059 (повторы за загрузку): CoreTime `no mib to monotonic clock conversion` (~18);
  MobileGestalt `giving up waiting for match` (6–10, каждое — **ожидание 5 с**) + `Unable to get
  AppleDiagnosticDataAccess service` (6); Wi‑Fi `"no-sdio-devices" property not found`; locationd открывает
  `/dev/dlci.spi-baseband.cl1` (22); AppleKeyStore (8–20 у securityd, installd, imagent…); mediaserverd `nort` и
  самоубийство по своему сторожу (ReportCrash + stackshot = `kernel bkpt handled by KDP`); accountsd pc=0 (36).
  QEMU-стенд воспроизводит почти всё (тот же userland, образ `q-nowd.img`, `rd=disk0s2`), так что проверять можно там.
  Счётчики: `tools/count-hw-spam.sh <лог>`.
- Причины (статический разбор, libMobileGestalt/CoreTime в dyld_shared_cache):
  - CoreTime читает `sysctlnametomib("kern.monotonicclock")` — 32-битные секунды с загрузки (на iPhone публикует PMU).
  - MobileGestalt `copySyscfgData`: `IOServiceMatching("AppleDiagnosticDataAccess")`, если нет — ждёт 5 с, потом
    свойство `AppleDiagnosticDataSysCfg` (CFData ≥ 24 байт, магия `gfCS`). Ещё одно ожидание 5 с — `IONetworkController`
    (MAC Wi‑Fi).
  - Wi‑Fi: MobileGestalt/MobileWiFi ищут `no-sdio-devices` (ненулевое = Wi‑Fi нет) под `IOPlatformExpertDevice`.
- **0061**: `kern.monotonicclock` = аптайм ядра. **0062** (D-031): сервис `AppleDiagnosticDataAccess` с syscfg из
  одного заголовка (без ключей, ничего не выдумано) и `no-sdio-devices = 1` на корне DeviceTree; `galaxys_stubs=0`
  выключает. **0063** (диагностика): при user pc=0 печатать состояние objc (не больше 3 раз).
- Первый прогон QEMU с 0062 — **паника на старте** (`IORegistryEntry::setProperty` до `init()`, моя ошибка;
  `docs/logs/qemu-ios6-0062-panic-setproperty.log`). Бутер телефона `27a0390f…`, собранный до этого, с ней бы не
  загрузился — не использовать. Исправлено.
- **Запущено в QEMU** (по 25 мин, до/после: `docs/logs/qemu-ios6-0061-before.log`, `qemu-ios6-0061-0063-after.log`):

  | счётчик | до | после |
  |---|---|---|
  | CoreTime monotonic | 16 | 0 |
  | MobileGestalt: ожидание 5 с | 9 | 3 |
  | MobileGestalt: нет syscfg | 6 | 0 |
  | Wi‑Fi no-sdio / device not found / wifi addr NULL | 4 / 2 / 1 | 0 / 0 / 0 |
  | backboardd / SpringBoard / Setup запущены (метка `galaxys top`) | 36 / 65 / 200 | 31 / 60 / 185 |

  Новых сообщений вместо старых нет (SpringBoard/lockdownd пишут один раз `WiFi: no WiFi Hardware!`). Оставшиеся 3
  ожидания — locationd/atc после `Could not determine UDID version` (не разобрано).
- **accountsd, 0063, запущено в QEMU** (упал 3 раза): у метакласса, созданного во время работы, в куче лежит метод
  `+_PFMOClassFactoryData` с **IMP = 0** (кэш: `328bfa1f 1e595f90 00000000`); статический список CoreData в общем кэше
  цел и правильно сдвинут (`327b4ac1` = `30f1cac1` + slide `0x1898000`). NULL IMP в `class_addMethod` — это то, что
  возвращает `imp_implementationWithBlock`, когда libobjc не может сделать `vm_remap` страницы трамплинов из общего
  кэша. Гипотеза, не проверена. 0064 — трасса неудачных `vm_remap` (и всех у accountsd).
- Не закрывается ядром (D-031): AppleKeyStore (нужна семантика сумки ключей), аудио (mediaserverd), baseband GPS
  (locationd). IOWatchDogTimer/PMU сознательно не публикуются: включат сторож, который роняет SpringBoard.

## 2026-12-21 (ночь) — accountsd: ловушки mach_vm_deallocate/protect не работали (0064, 0065); сон системы (0066)
- **0064** (диагностика, запущено в QEMU, `docs/logs/qemu-ios6-0064-remap-fail.log`): все `vm_remap` у accountsd
  падают с `KERN_NO_SPACE`. Это страница трамплинов libobjc (`imp_implementationWithBlock`): libobjc делает
  `vm_allocate` на 2 страницы, `vm_deallocate` второй и `vm_remap` текста трамплинов на её место по фиксированному
  адресу. Вторая версия трассы показала, что целевая страница после `vm_deallocate` **осталась занята**.
- **Причина.** iOS передаёт Mach-ловушки -12 (`mach_vm_deallocate`) и -14 (`mach_vm_protect`) в регистрах
  32-битными словами (адрес lo/hi, размер lo/hi). А в этом ядре `mach_vm_address_t`/`mach_vm_size_t` 32-битные, и
  родная структура аргументов читает **размер = старшее слово адреса = 0**. Отсюда `deallocate(size 0)` и
  `protect(size 0)` возвращают успех и ничего не делают. На телефоне и в QEMU с самого начала каждый
  пользовательский `mach_vm_deallocate` протекал, а каждый `mach_vm_protect` игнорировался. Сборка Leo это уже
  декодировала (`ios7leo_vm_deallocate64`), `vm_allocate` (-10) на ARMPBA8 тоже (`ios7lab_vm_allocate`).
- **0065**: то же декодирование для -12/-14 при `ios7lab_vmabi=1` (он в аргументах загрузки телефона).
  Запущено в QEMU: первые вызовы выглядят правильно (например, `vm_deallocate64 addr=000ac000 size=0000000c` —
  массив портов от `task_threads`). accountsd: было 4 запуска и 3 краша (pc=0) за 25 мин, стало **1 запуск, 0
  крашей, 0 неудачных remap**. Нарушений NX столько же (7), новых крашей нет.
- **Паника после 0065** (`docs/logs/qemu-ios6-0065-sleep-panic.log`): powerd, который теперь работает, через
  ~25 мин простоя попросил сон. Цепочка `PM response took …` → `disk_sync_callout` → `IOHibernateSystemSleep` →
  data abort. Пути sleep/wake на порту нет, на телефоне был бы вечный чёрный экран. **0066** (D-032):
  `checkSystemCanSleep` отказывает, как при `SleepDisabled`; `galaxys_sleep=1` возвращает старое поведение.
  Прогон 2500 с с 0066 (`docs/logs/qemu-ios6-0065-0066-after.log`): паники нет, но **запроса сна в этот раз не
  было** (момент плавает), то есть сам отказ в работе ещё не виден. Прогон 3600 с (`/root/galaxys-work/logs/night-sleep2.log`
  в WSL) — тоже ни запроса сна, ни паники, accountsd 0 крашей. 0066 собран и стоит в ядре, срабатывание не наблюдалось.
- SpringBoard SIGKILL сам себе (fix1b/dealloc/nosleep, в base нет) — не регрессия 0061/0062: идёт после 4–5-й смерти
  mediaserverd (`InitializeSystemSoundPorts … kill mediaserverd`), base остановился раньше (метка top 258).
- Сводка прогона 0061…0066 (2500 с): CoreTime 0, syscfg 0, Wi‑Fi 0, ожиданий MobileGestalt 3, accountsd 0
  крашей, паник 0. backboardd/SpringBoard/Setup на метках top 32/61/181.
- **Бутер телефона** `local/flash/sdcard-ios6/card/galaxys/booter.bin` SHA-256
  `26d3780e90de69bed9ded21cee8e5a005947a55edd3ed3fa718d863bf8d3b3f9` (0059…0066). Собрано, на карту **не
  положено**, на телефоне не запускалось. Бутер `27a0390f…` недействителен (паника 0062).
- Не закрыто: AppleKeyStore, аудио (mediaserverd сам себя убивает; SpringBoard после `InitializeSystemSoundPorts … kill mediaserverd` тоже убивает себя SIGKILL, backboardd его перезапускает),
  baseband GPS, 3 ожидания MobileGestalt (`udid-version`). Не проверен на телефоне тач и текст паники (0059/0060).
  Они входят в новый бутер.

## 2026-12-21 — mediaserverd висит в VirtualAudio; лог телефона 0066; таймеры потоков (0067, 0068)
- **Лог телефона** с бутером `26d3780e…` (0059…0066), `docs/hw/logs/phone-ios6-0066.log`. Паник нет,
  вызовы `vm_deallocate64` и remap у accountsd проходят. Но accountsd всё равно падает 4 раза (pc=0, lr в общем
  кэше, причина пока не разобрана, в QEMU такого нет).
- **Тач на телефоне**: чип отдаёт касания, драйвер кладёт события в очередь HID, backboardd их читает (в ASL
  `[touch] Digitizer: count 1`, `Path index 1`) и шлёт SpringBoard сообщения 0/40002 по 28 байт. До Setup
  ничего не доходит. backboardd читает очередь с отставанием в секунды, очередь на 4 КБ (17 событий)
  переполняется (`HID queue full`).
- **mediaserverd** (QEMU). Отчёты ReportCrash в `/var/logs/CrashReporter` (снято с qcow2): 68 раз клиенты
  просили его убить по RPC-таймауту: `fig rpc timeout -- FigPlayerRemoteCreate` (19),
  `AudioSessionSetProperty` (voiced, 43), `InitializeSystemSoundPorts` (SpringBoard, 6). Он не падает, а висит.
- **0067** (диагностика): при SIGKILL самому себе печатаются стеки пользовательских потоков (цепочка r7) и
  образы вне общего кэша (`dyld_all_image_infos`). Запущено в QEMU (`docs/logs/qemu-ios6-0067-mediaserverd-ubt.log`):
  главный поток `FigPlayerCMSessionOneTimeInitialization` → `AudioObjectGetPropertyData` → плагин
  `/Library/Audio/Plug-Ins/HAL/VirtualAudio.plugin` (без символов). Во втором экземпляре — взаимное ожидание
  мьютекса плагина (главный поток и поток dispatch через `AudioObjectSetPropertyData`). VirtualAudio строит
  маршруты поверх физических HAL-устройств, а их CoreAudio берёт из IOKit `IOAudio2Device`
  (`HAL_IOA2PhysicalDevice`). У нас такого сервиса нет. Чинится только драйвером IOAudio2 (протокол
  user client надо восстанавливать по CoreAudio), это [РЕШЕНИЕ] владельца.
- **Таймеры потоков.** В логе телефона все готовые потоки обычных приоритетов стоят на 4 (backboardd `p4/55`,
  launchd `p4/31`). Причина: `osfmk/arm/etimer.c` `timer_grab/timer_update` читают и пишут первые 8 байт
  `struct timer`, а это `tstamp`, не накопитель. CPU-время потока = время с последнего запуска, `sched_usage`
  растёт, приоритет падает до `MAXPRI_THROTTLE`. В сборке Leo уже исправлено. **0068** (та же реализация для
  ARMPBA8) запущено в QEMU дважды: приоритеты обычных потоков держатся (31), но фоновые демоны с базой 4
  (backupd, ptpd, softwareupdated, audio_device_arbitrator…) за ~20 мин почти не получают процессор: стоят
  готовыми на входе dyld (`docs/logs/qemu-ios6-0068-bg-starvation.log`). Одновременно locationd/imagent с p31
  ждут CPU по 1–3 с при 95% простоя. То есть есть ещё одна ошибка: готовые потоки не запускаются, пока процессор
  простаивает. Раньше её маскировало то, что все были на 4 и шли по кругу. 0068 из серии убран до её исправления.

## 2026-12-21 — планировщик: QEMU съедал опрос UART (0071), таймеры потоков возвращены (0068)
- **Почему фоновые демоны голодали с 0068.** 0069 печатает очередь процессора: она цела (биты = занятые
  уровни, `mis 0`), но в ней 30–68 готовых потоков. Счётчик top (по `computation_metered`) показывал
  «95% простоя», а процессорные таймеры (с 0068 они верные) — idle 0% с ранней загрузки.
- **0070** (диагностика): на каждом тике часов считаем режим (user/kernel), адрес в ядре и текущий поток;
  отчёт top печатает сводку раз в 10 с, а подробности — пока процессор в основном занят (до 20 раз).
  Результат в QEMU: 450–560 из ~550 тиков за 10 с — поток ядра p95 на адресе в `RealView_getc`.
- **Причина:** `serial=3` запускает `serial_keyboard_poll` (MAXPRI_KERNEL), он каждые 16 мс зовёт
  `_serial_getc` и ждёт -1 сразу. `RealView_getc` (pexpert/arm/pe_realview.c, только лаборатория QEMU)
  вместо этого крутил до 0x80000 чтений регистра PL011, а в QEMU каждое чтение — эмуляция MMIO. Поток
  съедал ~95% процессора во **всех** прогонах QEMU с начала проекта. На телефоне `GalaxyS_getc` не ждёт.
- **0071**: `RealView_getc` возвращает -1 при пустом FIFO. Запущено в QEMU с 0068–0071
  (`docs/logs/qemu-ios6-0068-0071-getc-fix.log`, 1200 с): backboardd / SpringBoard / Setup после top
  9 / 16 / 29 (было 31 / 60 / 185), готовых потоков, ждущих > 60 с, нет (было ~66 из 80), приоритеты
  разные (imagent p13/31, SpringBoard p15/47 под нагрузкой), простой процессора появился. panic 0.
  mediaserverd/voiced убивают себя 34 раза: система быстрее, а mediaserverd всё так же висит в
  VirtualAudio (нет IOAudio2Device).
- Цифры QEMU до 0071 и после несравнимы: раньше пользователю доставалось ~5% процессора.
- 0068 возвращён в серию. Для телефона главное — 0068 (там все готовые потоки стояли на p4). 0070 на
  телефоне покажет, куда уходит процессор.
- **Бутер телефона собран** (0059…0071, ядро от 09:07): `local/flash/sdcard-ios6/card/galaxys/booter.bin`,
  SHA-256 `6d9468014454375cda4147bae5a922bb377f4cc34059be139d888aceaf8b0090`. На карту не положен, на
  телефоне не запускался. Ждём: готовые потоки не на p4, строки `galaxys tick` (куда уходит процессор),
  быстрее появление Setup и отклик тача.

## 2026-12-21 — лог телефона 0071: приоритеты в норме; тач получал x/y = 0 (0072); SpringBoard гаснет из-за звука
- **Запущено на телефоне** с бутером `6d946801…` (0059…0071), `docs/hw/logs/phone-ios6-0071.log`. Setup
  появился после top 18 (было 19). Паник нет. Лог кончается в 323 с, когда SpringBoard убил сам себя
  (экран погас).
- **0068 на телефоне работает**: готовые потоки на своих приоритетах (backboardd p48/55, launchd p31/31,
  locationd p26/31), а не на p4. Тики (0070): процессор занят в начале загрузки, после ~200 с в основном
  простаивает (idle 7481 из 8265 тиков в 304 с).
- **Тач.** Касание доходит до backboardd (в ASL `[touch] Digitizer: count 1`, `is touching 1/0` верно), но
  `digitizer point: 0.000000 0.000000`. В пакете x = 0x5582, y = 0xf607 (≈0.334, 0.961). По IOKit из общего
  кэша iOS 6.1.3: `_IOHIDEventCreateWithData` копирует событие в объект с +0x20, а
  `_IOHIDEventCreateDigitizerEvent` пишет x/y/z в +0x40/0x44/0x48 объекта, то есть база события 32 байта, и
  координаты начинаются с +0x20 данных, а не с +0x18. Наша структура (0048/0056) была смещена на 8 байт:
  backboardd читал x/y из пустых полей. **0072**: 8 запасных байт перенесены с конца на место после depth,
  смещения закреплены `static assert`. Собрано, на телефоне ещё не проверено.
- **Почему погас экран.** Стек SpringBoard (0067): `AudioServicesAddSystemSoundCompletion` (из PhotoLibrary)
  → RPC к mediaserverd → таймаут → `FigRPCTimeout_KillAndForceCrashReport` → SpringBoard убивает себя.
  Корень всё тот же: mediaserverd висит в VirtualAudio (нет IOAudio2Device).
- **Бутер телефона** (0059…0072): `local/flash/sdcard-ios6/card/galaxys/booter.bin`, SHA-256
  `40f6a09611b708502935f8f03c1057ea7bc4b5bc86ecee03c9cb9aec5a48fe3b`. На карту не положен.

## 2026-12-21 — паника телефона из-за диагностики сбоев (0073)
- **Запущено на телефоне** с бутером `40f6a096…` (0059…0072), `docs/hw/logs/phone-ios6-0072-panic.log`:
  panic в 147 с, до Setup не дошло, тач 0072 не проверен. `fud` («Nothing left to do, exiting.») на выходе
  обратился к 0xc0000008 (половина ядра). Наши заметки о сбое (trap.c) затем снимали слова под адресом
  сбоя: `copyin(0xbfffff08)`. В этом порту `copyin` считает адрес ≥ 0x80000000 адресом ядра
  (`copyio_kernel` в bcopyinout.s, без восстановления после сбоя), и само чтение дало
  `Kernel data abort` в `.Lcopyio_copy8_loop` ← `sleh_abort`.
- **0073**: все диагностические чтения по адресам из регистров/памяти процесса (заметки о сбое, peek 0063,
  ubt 0067, сообщение dyld, обратная трасса, выборка 0040) идут через `galaxys_ucopyin/ucopyinstr`,
  которые отказывают вне [0, VM_MAX_ADDRESS). `copyin` не менялся. Собрано (бутер
  `dcf9fad678e801becb3928ae2f5d94c1069db6c80bc5e4d9838b78b38ee58a2f`, 0059…0073), не запускалось.

## 2026-12-21 — лог 0073: backboardd видит касания с верными координатами, но опаздывает (0074)
- **Запущено на телефоне** с бутером `dcf9fad6…` (0059…0073), `docs/hw/logs/phone-ios6-0073.log`. Паник нет.
  После 0072 backboardd пишет настоящие точки (`digitizer point: 297 913` … `395 931`, экран 640×960).
  Setup на касания не реагирует. Владелец делал свайпы по низу экрана (iOS x ≈ 200 → 560, y ≈ 910).
- backboardd читает событие через 4–10 с после касания. Наша категория NSLog `touch` (0059) даёт по 6 строк
  через syslogd на событие, syslogd съедает 16–34% CPU. Очередь (17 событий) на свайпе переполняется
  (8 потерь), теряются и события «отпустил»: backboardd долго видит `is touching: 1`.
  В 276.2 с backboardd послал Setup сообщение id 123 (84 байта), что это — пока не ясно.
- Куда уходит процессор при загрузке (0070): fsck_hfs ~30 с подряд (25–60 с, до 95% CPU) на каждой
  загрузке; потом syslogd до 34%; в остальное время процессор в основном простаивает (ожидания/таймауты).
- **0074**: убраны категории `touch`/`multitouch-plugin` из BackBoardLogging; движения пальца в очередь
  не чаще раза в 40 мс и только пока свободно ≥ 4 места (нажал/отпустил не теряются); трасса Mach-сообщений
  включается, когда backboardd забирает события (12 окон по 0.6 с), без syslogd/notifyd/launchd.
  Собрано: бутер `5e680241d659f42a95fd711d31201365e04d5f4a56d20f204982abba6a2bd2b0` (0059…0074), не запускалось.

## 2026-12-21 — лог 0074: касания доходят до SpringBoard, ползунок не едет (0075)
- **Запущено на телефоне** с бутером `5e680241…` (0059…0074), `docs/hw/logs/phone-ios6-0074.log`. Паник нет.
  backboardd забирает события сразу (head == tail), опоздания больше нет. Каждое касание backboardd
  отправляет как GSEvent (`id 123`, 140 байт) в **SpringBoard**: «slide to set up» в iOS 6 — это экран
  блокировки SpringBoard, Setup.app появляется после разблокировки. Владелец видит реакцию: подпись ползунка
  пропадает или перестаёт переливаться при касании. Главный поток SpringBoard в это время в обычном run loop.
- Ползунок не едет. (1) В первом свайпе T5 читается пачками раз в ~0.5 с (запасной опрос раз в 50 тиков,
  CHG не виден) — 2–3 точки на свайп. (2) Свайпы начинаются в iOS x ≈ 208–224 из 640, а ручка ползунка в
  iOS 6 у левого края (~20–150): либо палец правее ручки, либо картинка/касание не совпадают — нужна сверка
  по фото. Картинка выводится 480×720 с полосами по 40 px сверху и снизу (640×960 → 3/4), касание
  пересчитывается так же.
- **0075**: пока палец на экране, T5 читается на каждом тике (10 мс), независимо от CHG.
- Собрано: бутер `0b6aa459c9066eb4da93fc0f907bafaebcaf47875582b6f6c132fd256205fee7` (0059…0075), не запускалось.

## 2026-12-21 — тач работает на телефоне; половинный масштаб и «Enter Passcode» (0076, 0077)
- **Запущено на телефоне** с бутером `0b6aa459…` (0059…0075), `docs/hw/logs/phone-ios6-0075.log` + фото владельца.
  **Тач работает:** «slide to set up» сдвинулся, открылся экран «Enter Passcode», клавиши нажимаются.
  Решило 0075 (опрос чипа каждые 10 мс, пока палец на экране).
- Половина интерфейса (клавиатура, строка состояния, ползунок) вдвое меньше. Причина: libMobileGestalt
  `__copyFrameBufferInfo` берёт `main-screen-scale` из `IODeviceTree:/chosen` `display-scale`, а точки на дюйм —
  через IOMobileFramebufferGetDotPitch (селектор 7). Ни того ни другого не было; GraphicsServices сам ставит
  2.0 для 640×960, поэтому текст правильного размера, а картинки, нарисованные по ответу MG, — 1×.
- «Enter Passcode»: нет AppleKeyStore, `MKBGetDeviceLockState` = -1 (D-034).
- SpringBoard по-прежнему умирает примерно через 5 мин (кончается RPC к mediaserverd) — звук не сделан.
- **0076:** `/chosen display-scale = 2`, селектор 7 → 326; AppleKeyStore только с состоянием блокировки = 3.
  **0077:** тач-диагностика (лог статуса, трассы Mach, снимки потоков) выключена, `galaxys_touchdiag=1` возвращает.
- Собрано: бутер `d164869b9704c7b1867ca1c63684fa4c67228b46b278a843f09c8f90252dc87b` (0059…0077), положен на карту, не запускалось.

## 2026-12-21 — mediaserverd: где именно висит (разбор, без изменений кода)
- Лог телефона 0075, стеки при самоубийстве (0067, slide 0x02764000): главный поток
  `FigMediaServerStart → FigPlayerCMSessionOneTimeInitialization (pthread_once) → CoreMedia → pthread_mutex_lock`;
  поток dispatch `CoreMedia → AudioToolbox → AudioObjectSetPropertyData → VirtualAudio → pthread_mutex_lock`;
  сторож `FigSemaphoreWaitRelative` → `kill` себе. Два потока ждут два разных мьютекса — взаимная блокировка.
  Перед каждой: `VirtualAudio_PlugIn.cpp[725]: HALIsInitingOrExitingListener(): CAException thrown: nort`
  (вероятно, мьютекс плагина остаётся захваченным после исключения на пути «нет физического устройства»).
- VirtualAudio строит устройства по классам `Device_Codec_Aspen`, `RoutingHandler_*_N90_N92` поверх физических
  HAL-устройств из IOKit `IOAudio2Device` (код `HAL_IOA2PhysicalDevice` в CoreAudio без символов). Есть и
  `NullHALPlugin.pdev` (физическое устройство «Null», грузится), и класс `va::Device_Null_Aspen`, но для N90
  VirtualAudio ждёт кодек.
- Варианты: (1) ядерный `IOAudio2Device` — «тихий кодек» N90 с таймером вместо DMA (настоящее решение, протокол
  надо восстанавливать по CoreAudio, несколько сессий; потом на него же ляжет WM8994); (2) быстрый опыт в QEMU:
  отключить mediaserverd через overrides launchd на `/private/var`; (3) быстрый опыт: скрыть от mediaserverd
  `VirtualAudio.plugin` (boot-arg в ядре). Выбор — владельца.

## 2026-12-21 — лог 0077: масштаб исправлен, экран гаснет после слайда (0078)
- **Запущено на телефоне** с бутером `d164869b…` (0059…0077), `docs/hw/logs/phone-ios6-0077.log` + фото.
  Масштаб 2× по всему интерфейсу (строка состояния, батарея, ползунок во всю ширину, «линовка»), появилось
  яблоко при загрузке. Setup на экране с 211.8 с, паник нет.
- В 226 с владелец сдвинул ползунок (97,861 → 622,869). SpringBoard деактивирует purplebuddy, активирует
  `com.apple.mobilephone` и сразу гасит экран: `BKHIDSetBacklightFactorPending 0`, `[display] Set Blanked: YES`.
- AppleKeyStore из 0076 находится (`connect_to_service: Obtained connection`), но MobileKeyBag `initUserClient`
  сначала вызывает селектор 0 без аргументов и при ошибке бросает соединение (`Can't open user client`).
  Селектор 17 так ни разу и не вызвали; profiled: `Locking device`. SpringBoard считает, что пароль есть.
- **0078**: селектор 0 без аргументов → успех (открытие), остальное как в D-034.
- Собрано: бутер `451890d93617f4a1e1109381048c2178b306867e24e0a66b6c6302630102dc36` (0059…0078), не запускалось.

## 2026-12-21 — лог 0078: паника ядра в copypv, телефон «висит на яблоке» (0079)
- **Запущено на телефоне** с бутером `451890d9…` (0059…0078), `docs/hw/logs/phone-ios6-0078.log`; телефон
  был на зарядке (MAX8998: external power, charging, 51 %). Зарядка ни при чём: на 218.15 с паника.
- fsck_hfs шёл до 65 с (раньше ~30 с), SpringBoard и Setup поднимались, кадры iOS рисовались с 211.9 с.
  Keystore 0078 работает: `selector 0 (open)` → `selector 17 (lock state -> 3, no passcode)` у imagent,
  wifid, securityd.
- voiced убил себя (сторож, ждёт mediaserverd) в 218.03 с; в 218.15 с в потоке voiced `read()` сжатого файла:
  `panic: Kernel stack memory corruption detected` — `decmpfs_read_compressed → cluster_copy_upl_data →
  uiomove64 → copypv → __stack_chk_fail`.
- Причина — две ошибки порта, которые сошлись:
  1. `copypv` (osfmk/arm/loose_ends.c) дважды проверяет одно и то же условие, и копия «физическая страница →
     пользовательский адрес» (каждый `read()` через UPL) идёт простым `bcopy`: без восстановления после
     ошибки страницы и привилегированными записями мимо защиты пользовательских страниц.
  2. `copyinframe` (bcopyinout.s; его зовёт `OSBacktrace`, а DEBUG-ядро зовёт тот на каждом создании/коммите
     UPL) ставит `thread->recover` и не снимает, а путь ошибки не снимает r4 со стека. Следующая ошибка
     страницы в ядре без своего восстановления (здесь `bcopy` в страницу умирающего voiced) «восстанавливается»
     в `_copyinframe_error` и возвращается с чужим стеком → канарейка copypv.
- **0079**: copypv — `copyout`/`copyin`, если одна сторона пользовательская (bcopy только для пар ядро/физ.),
  `KERN_FAILURE` при ошибке; copyinframe восстанавливает прежний `recover` на обоих путях и снимает r4.
- Собрано: бутер `eb9f8a5f5d500246885dacdedc551d35c73fe8a65a9160992d7d4b5e8bf035a5` (0059…0079), не запускалось;
  дымовой прогон в QEMU запущен.

## 2026-12-21 — лог 0078b: без зарядки iOS сама выключила телефон по батарее
- **Запущено на телефоне** с бутером `451890d9…` (0059…0078) без кабеля, `docs/hw/logs/phone-ios6-0078b.log`.
  MAX17040: 6 % / 3612 мВ на старте, 5 % / 3570 мВ на 110 с (на зарядке от USB ПК в логе 0078 было 51 % /
  3802 мВ — напряжение под зарядом завышает оценку, батарея фактически почти пуста).
- 173.6 с: `SpringBoard: Shutting down immediately due to kIOPMPSAtCriticalLevelKey battery notification` —
  штатное выключение iOS по данным нашего драйвера батареи; 196 с `Userspace shutdown begun`, SpringBoard и
  backboardd завершились, launchd добивает зависших (ubd). Паники нет. mediaserverd по-прежнему убивает себя.
- Бутер `eb9f8a5f…` (0059…0079) положен на карту по просьбе владельца, SHA на карте сверен.

## 2026-12-21 — лог 0079: после слайда — выбор языка, затем SpringBoard убивает себя из-за звука
- **Запущено на телефоне** с бутером `eb9f8a5f…` (0059…0079), на зарядке (49 %), `docs/hw/logs/phone-ios6-0079.log`
  + фото: после слайда через ~10 с открылся экран выбора языка Setup (keystore 0078 работает), затем яблоко
  ~1 мин и снова Setup. Паник нет, ядро проработало 300+ с.
- Причина перезапуска интерфейса: `SpringBoard: InitializeSystemSoundPorts posting message to kill mediaserverd`,
  через 0,5 с `sigkill SpringBoard -> SpringBoard` (214 с и 299 с). mediaserverd по-прежнему каждые ~20–40 с
  убивает себя после `HALIsInitingOrExitingListener(): CAException thrown: nort`, voiced тоже. Без рабочего
  mediaserverd системные звуки SpringBoard не инициализируются — нужен аудио-драйвер (D-035).
