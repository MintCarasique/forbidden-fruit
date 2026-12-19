# iOS 6.1.3 на Samsung Galaxy S (GT-I9000)

Долгосрочный исследовательский порт: XNU + 32-битный userland iPhone 4 (iOS 6.1.3, 10B329) на
Samsung Galaxy S GT-I9000 (S5PV210 / Hummingbird, Cortex-A8).

Ориентиры — [xnu-hd2](https://github.com/Garysss123/xnu-hd2) (iOS 7 на HTC HD2, 2026-10) и
[iOS on iPod nano](https://github.com/nfzerox/iOSOniPodNano) (iPhone OS 1–10 на iPod nano 7G, 2026-11).

**Статус (2026-12-19):** M1 выполнен — toolchain в Docker (WSL), ядро xnu-hd2 собирается и
загружается в QEMU до `launchd` ([docs/build.md](docs/build.md)). Подробное ТЗ — `docs/PLAN.md`,
правила для исполнителя — `AGENTS.md`. Кода под Galaxy S (таргет S5PV210) ещё нет.

## Цель

- Устройство: GT-I9000 (galaxysmtd), Samsung S5PV210, Cortex-A8 1 ГГц, 512 МБ RAM,
  480×800 Super AMOLED (FIMD + панель s6e63m0), PowerVR SGX540, OneNAND (загрузчики, EFS) + moviNAND 8/16 ГБ, microSD.
- ОС: **iOS 6.1.3, сборка 10B329, iPhone 4 (iPhone3,1 / N90AP), armv7** — обоснование в
  [docs/DECISIONS.md](docs/DECISIONS.md).
- База: XNU-порт `xnu-hd2` (цель `QSD8250_LEO`, ARMv7 Thumb); board-код SoC — по образцу
  `pe_s5l8930x.c` (Apple A4, родственник S5PV210) — см. D-004.
- Загрузчик: U-Boot aries (уже умеет грузить с microSD), запасной путь — SBL/Heimdall.
- Не цели первого этапа: телефонная связь, GPU-ускорение, App Store, повседневная пригодность.

## Структура

| Путь | Что это |
| --- | --- |
| `AGENTS.md` | правила для исполнителя (агента) |
| `docs/PLAN.md` | подробное ТЗ: вехи M0.5–M9, карта железа, контракт загрузки, риски |
| `docs/DECISIONS.md` | журнал принятых решений (версия, build, железо) |
| `docs/JOURNAL.md` | хронологический журнал прогресса |
| `docs/build.md` | как собрать toolchain, ядро и QEMU-лабораторию |
| `tools/`, `patches/` | скрипты сборки и патчи к xnu-hd2 |
| `references/xnu-hd2/` | клон эталонного XNU-порта для HD2 (ветка `xnu/hd2-source`) |
| `references/linux-s5pv210/` | mainline DTS для Galaxy S (карта железа, адреса, прерывания) |

`references/xnu-hd2/` в git не входит (внешний клон со своим git, см. `.gitignore`); DTS-файлы в
`references/linux-s5pv210/` хранятся в репозитории (лицензия GPL-2.0, из mainline Linux).

## Правила работы

- Проприетарные компоненты Apple (IPSW, userland, дампы) в репозиторий не коммитим — только
  собственный код, скрипты и ссылки. Для локальных экспериментов держим их вне git.
- До любых прошивок — бэкап EFS/IMEI (живёт в OneNAND) и оригинального Android-образа.
- U-Boot и всё остальное — на microSD, раздел KERNEL трогаем только осознанно.
- Каждый этап фиксируем в `docs/JOURNAL.md`: что сделано, чем проверено, что не работает.
