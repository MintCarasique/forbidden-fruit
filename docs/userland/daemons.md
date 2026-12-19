# Userland iOS 6.1.3 в QEMU: демоны (M3)

Источник: `docs/logs/m3-qemu-ios6.txt` (2026-12-19), ядро xnu-hd2 ARMPBA8 + патчи 0001–0009,
boot-args `rd=disk0s1 ios7lab_sdroot=1 ios7lab_vmabi=1 galaxys_ios6=1 -v`, rootfs 10B329 без правок.

«exec OK» значит: ядро выполнило `posix_spawn`/exec (dyld + общий кэш отработали). Дальнейшая
судьба процесса (работает / упал / ждёт железо) в этом прогоне ещё не разбиралась — см. «Дальше».

| Процесс | Запуск | Примечание |
| --- | --- | --- |
| `/sbin/launchd` | **работает** | `*** launchd[1] has started up ***`, verbose → /dev/console |
| `/sbin/fsck_hfs` (×2) | работает | disk0s1, disk0s2: QUICKCHECK, FILESYSTEM CLEAN |
| `/sbin/mount` | работает | `/` ro, journaled; `/private/var` rw |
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
| `/sbin/mount_nfs` | ошибка exec 2 | ENOENT — нет в rootfs, ожидаемо |
| `/usr/libexec/CrashHousekeeping` | exec OK |  |
| `/usr/libexec/UserEventAgent` | exec OK |  |
| `/usr/libexec/accessory_device_arbitrator` | exec OK |  |
| `/usr/libexec/atc` | exec OK |  |
| `/usr/libexec/atwakeup` | exec OK |  |
| `/usr/libexec/audio_device_arbitrator` | exec OK |  |
| `/usr/libexec/backboardd` | exec OK | последний в логе; дальше — GPU/дисплей (M8) |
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
| `/usr/sbin/syslogd` | exec OK | стартовал, открывает /dev/dtracehelper → ENOENT (норма) |
| `/usr/sbin/wifid` | exec OK |  |

## Длинный прогон (600 с) — `docs/logs/m3-qemu-ios6-long.txt`
- 61 запуск: дополнительно `notifyd`, `securityd`, `daily`, `mstreamd`, `profiled` и
  **`/System/Library/CoreServices/SpringBoard.app/SpringBoard` (exec OK)**.
- `powerd`: EXC_BAD_INSTRUCTION в общем кэше (pc `0x33f855d4`) → launchd перезапускает его.
  Подозрение: инструкция/копроцессор, не поддержанный лабораторным ядром — разобрать.
- `mediaserverd`: «Data/Stack execution not permitted … read-write» (JIT/исполнение из данных).
- `mDNSResponder`, `imagent` перезапускаются (падают — причина не разобрана).
- Около 8-й минуты — **паника ядра**; текст паники в серийный лог не попал (только «Waiting for
  remote debugger»). Следующий шаг — убрать `debug=0x16e`-ожидание и вывести строку паники.

## Разбор (D-009) и стабильный прогон — `docs/logs/m3-qemu-ios6-stable.txt`
- **Паника на 8–13-й минуте** — не авария, а зависание: `ReportCrash` вызывает
  `stack_snapshot` → `bkpt` → KDP; после снимка возврат шёл на тот же `bkpt`, второй вход ждал
  отладчика. Исправлено патчем 0010 (по пути найдены и исправлены неверный `__abort_count`
  и порча SVC `sp` при возврате из prefetch abort ядра — проявлялась как срабатывание
  stack protector в `stack_snapshot2`).
- После этого — assert `pmap->pm_stats.wired_count >= 1` в `launchd` (ошибка учёта wired
  в pmap xnu-hd2) → патч 0011 (ограничение нулём).
- Итог: ~17 минут без паники, 82 запуска процессов, снимок стеков проходит.
- **`powerd`** — не ошибка эмуляции: `udf` (`__builtin_trap`) в `_CFBasicHashAddValue+0x28`,
  стек `CFDictionaryAddValue ← _addDefaultEnergySettings ← IOPMCopyPowerProfiles ←
  _copyActivePMPreferences` (IOKitUser). CF останавливает процесс при добавлении в
  неизменяемый словарь или словарь с испорченным типом — вероятно, ответ IOPM/IORegistry
  отличается от iPhone (нет PMU/драйвера питания). Падает в цикле, систему не роняет.
  Следующий шаг — посмотреть, какие свойства IOPMrootDomain/батареи читает `IOPMCopyPowerProfiles`.
- `mediaserverd`, `mDNSResponder`, `imagent` — по-прежнему перезапускаются, не разобраны.

## Дальше
- Тестовая служба, вызывающая `stack_snapshot` сразу после загрузки (проверка 0010 за ~2 минуты).
- Длинный прогон: что делает `backboardd` (ожидаемо ждёт IOMobileFramebuffer/IOSurface/GPU).
- Отключать по одному демоны, ждущие отсутствующее железо (baseband/CommCenter, BT, Wi-Fi) —
  через `launchctl unload`/правку `/System/Library/LaunchDaemons` в lab-копии rootfs, с записью здесь.
