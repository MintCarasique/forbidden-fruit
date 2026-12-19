# Сборка: окружение, ядро, QEMU-лаборатория

Проверено 2026-12-19 на Windows 11 + WSL2 Ubuntu 24.04 (root, Docker в WSL).
Все скрипты запускаются **из WSL** от root; рабочие копии и сборки — в `/root/galaxys-work`
(родная ФС WSL: регистрозависимость и скорость; на `/mnt/d` XNU собирать не надо).

Из PowerShell/Git Bash вызывать так (иначе Git Bash исказит пути):

```powershell
wsl -d Ubuntu-24.04 -- bash tools/fetch-sources.sh
```

## 1. Внешние исходники
`tools/fetch-sources.sh` — клонирует darwin-on-arm (darwin-sdk, xnu, GenericBooter, DeviceTrees,
dtc-AppleDeviceTree, ramdisk, image3maker), HTC-Leo GenericBooter, u-boot-aries, xpwn, cctools-port
в `/root/galaxys-work/src`. Версии — `tools/docker/versions.txt`.

## 2. Toolchain (Docker-образ `galaxys-darwin-toolchain`)
`tools/build-toolchain-image.sh` — `tools/docker/Dockerfile`: Ubuntu 14.04, clang-3.4,
darwin-sdk (cctools 895/ld64, mig, xcrun, image3maker), arm-none-eabi-gcc 4.8.
Особенности, уже учтённые в Dockerfile:
- clang-3.4 в trusty сам ставит `/usr/bin/clang` (симлинки ломают его);
- cctools несёт ltmain.sh от libtool 2.4.6 → перегенерация autotools;
- cctools `as` ищет бэкенды в `/usr/libexec/as/<arch>/as` → симлинк;
- нужен `DEVELOPER_DIR=/opt/Developer`; SDK называется `DarwinARM` (не `iphoneos`).
- `cc`/`as` в PATH образа — **Darwin-кросс**; хостовые утилиты собирать с `CC=gcc` и PATH без toolchain.

## 3. Ядро
`tools/build-kernel.sh <hd2|doa> <debug|development|release> <machine>`; `FRESH=1` — пересоздать копию.
- `hd2` — `references/xnu-hd2` целиком через `git archive` (без CRLF Windows-клона) + биты исполнения
  из эталона darwin-on-arm/xnu + `patches/root/*.patch` (вне `xnu/`) + `patches/xnu/*.patch`.
- Результат: `/root/galaxys-work/xnu-hd2/xnu/BUILD/obj/DEBUG_ARM_<MACHINE>/mach_kernel`, лог в
  `/root/galaxys-work/logs/`.

Собираются (2026-12-19): `doa armpba8`, `hd2 armpba8`, `hd2 qsd8250_leo` (с заглушками диагностики).
`s5l8930x` из дерева hd2 не собирается (nokextd-барьер, не нужен — свой таргет делаем в M2).

## 4. QEMU-лаборатория
`tools/build-lab-booter.sh hd2` — RealView DeviceTree (dtc-AppleDeviceTree), Image3 `krnl/dtre/rdsk`
(ramdisk darwin-on-arm), GenericBooter (RealView) → `lab-hd2/GenericBooter/uImage`.
`tools/run-lab-qemu.sh hd2 120 [boot-args]` — `qemu-system-arm -machine realview-pb-a8 -m 512`,
серийная консоль в `/root/galaxys-work/logs/qemu-hd2-last.log`.

## Патчи к xnu-hd2 (зачем)
| Патч | Что чинит |
| --- | --- |
| `root/0001-nokextd-allow-lab-and-galaxys` | режим no-kextd разрешён для ARMPBA8 и S5PV210_GALAXYS, не только LEO |
| `0001-iokit-storage-makefile` | в экспорте нет Makefile для `iokit/IOKit/storage` |
| `0002-libkern-hd2-notice-as-comment` | строка-уведомление `# HTC HD2 ...` ломает C/yacc |
| `0003-hd2-fix-cross-directory-includes` | 5 include по голому имени из чужих каталогов |
| `0004-hd2-complete-leo-source-lists` | HD2-файлы не в `files.arm`; своя `leo_scanout_row.c`; no-op заглушки 5 неопубликованных диагностик |
| `0005-decmpfs-builtin-zlib-types-3-4` | HFS+-сжатие zlib (типы 3/4) в ядре: без него не читается даже `/sbin/launchd` |
| `0006-pmap-ios6-commpage-alias` | commpage read-only по `0xffff1000` для dyld/Libc iOS 6 |
| `0007-trap-print-dyld-halt-message` | лаборатория: сообщение dyld (`r0`), стек пользовательского потока по `r7`, дамп prefetch abort ядра перед KDP |
| `0008-shared-region-lab-trace` | лаборатория: результаты map/slide общего кэша |
| `0009-galaxys-ios6-address-layout` | boot-arg `galaxys_ios6=1`: раскладка адресов iOS 6 при ABI `ios7lab_vmabi=1` |
| `0010-arm-resume-after-kernel-bkpt` | после `bkpt` в ядре (снимок стеков `stack_snapshot`) продолжать со следующей инструкции — иначе система зависает в ожидании отладчика; возврат из prefetch abort ядра через `return_to_kernel` |
| `0011-pmap-saturate-wired-count` | обход: `wired_count` в pmap ограничивается нулём вместо assert (D-009) |
| `0012-galaxys-register-s5pv210-target` | machine config `S5PV210_GALAXYS`, наследование ARMPBA8-ABI, исключение RealView (D-010) |
| `0013-galaxys-s5pv210-platform-expert` | платформа Galaxy S: UART2, VIC0–3, PWM-таймеры, экран U-Boot (исходники `work/galaxys/`) |
| `0014-galaxys-cp15-isb-barriers` | `isb` после CSSELR/CPACR для реального Cortex-A8 |

## 5. iOS 6.1.3 в QEMU (M3)
Нужен IPSW владельца в `local/ipsw/` и ключи в `local/keys/` (The Apple Wiki, кодовое имя
BrightonMaps). Всё Apple-содержимое остаётся в `/root/galaxys-work/apple` (WSL, вне git).
```powershell
wsl -d Ubuntu-24.04 -- bash tools/build-ipsw-image.sh
wsl -d Ubuntu-24.04 -- bash tools/extract-rootfs.sh
wsl -d Ubuntu-24.04 -- bash tools/make-labroot.sh
wsl -d Ubuntu-24.04 -- bash tools/build-kernel.sh hd2 debug armpba8
wsl -d Ubuntu-24.04 -- bash tools/build-lab-booter.sh hd2
```
Запуск (из WSL; SD-образ копировать перед каждым прогоном — система пишет в `/private/var`):
```
cp /root/galaxys-work/apple/labroot/sd-ios6.img /root/galaxys-work/apple/labroot/sd-run.img
SD=/root/galaxys-work/apple/labroot/sd-run.img bash tools/run-lab-qemu.sh hd2 300 \
  "rd=disk0s1 ios7lab_sdroot=1 ios7lab_vmabi=1 galaxys_ios6=1 debug=0x8 serial=3 -v"
```
- `tools/img3_lzss.py` — распаковка kernelcache (xpwn ломается на хвосте LZSS);
- `tools/hfs_tree_tar.py` + `hdutil untar` — перенос `/private/var` с владельцами (xpwn `extractall`
  падает на сжатых файлах и теряет uid/gid); `tools/docker/xpwn-readlink.patch` — `hfsplus readlink`.

### Автоостановка QEMU
`tools/run-lab-qemu.sh` останавливает QEMU, когда в логе появляется `STOP_RE` (по умолчанию
паника / ожидание отладчика / recursive abort), через `STOP_DELAY` секунд (по умолчанию 3).
`SECS` — верхний предел. Пример: дать системе 4 минуты после первого снимка стеков —
`STOP_RE='bkpt handled by KDP|panic\(' STOP_DELAY=240 SECS=1200`.

## Ядро для Galaxy S (M2)
```
wsl -d Ubuntu-24.04 -- bash tools/build-kernel.sh hd2 debug s5pv210_galaxys
```
→ `/root/galaxys-work/xnu-hd2/xnu/BUILD/obj/DEBUG_ARM_S5PV210_GALAXYS/mach_kernel`.
Исходники платформы правятся в `work/galaxys/`, патч 0013 пересобирается генератором
(`mkpatch` с новыми файлами).

## U-Boot и booter для телефона (M0.5, M4)

```powershell
wsl -d Ubuntu-24.04 -- bash tools/build-uboot.sh
wsl -d Ubuntu-24.04 -- bash tools/build-booter.sh
```
- `build-uboot.sh` — безопасный U-Boot aries (D-011) → `/root/galaxys-work/uboot/u-boot.bin`.
- `build-booter.sh` — после `build-kernel.sh hd2 debug s5pv210_galaxys`; GenericBooter + `booter/` →
  `/root/galaxys-work/booter-galaxys/out/{booter.bin,booter-dry.bin}`. Переменные: `RAMDISK=<файл>`,
  `BOOTARGS="..."` (по умолчанию `-v debug=0x8 serial=3 ios7lab_vmabi=1 galaxys_ios6=1 -galaxys-kprintf-fb`).
  Образ должен быть ≤ 32 МиБ (проверяется). Прошивка и запуск — `docs/hw/uboot.md`.
