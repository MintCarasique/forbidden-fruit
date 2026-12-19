# Аудит платформенных блоков xnu-hd2 для таргета S5PV210_GALAXYS (M2.4)

Дата: 2026-12-19. Основа — `references/xnu-hd2` @ 8137aa25. Решение — D-010.

Таргет Galaxy S идёт по пути **ARMPBA8**, а не Leo: именно на нём userland iOS 6 проверен в
QEMU (M3). Сборка определяет `BOARD_CONFIG_ARMPBA8=1` вместе с `BOARD_CONFIG_S5PV210_GALAXYS`
(`makedefs/MakeInc.def`, патч 0012).

## Блоки `BOARD_CONFIG_ARMPBA8` (~150 мест)

| Группа | Файлы | Что это | Galaxy S |
| --- | --- | --- | --- |
| ABI-адаптеры iOS (vmabi, shared region, kernelrpc, mach_msg, семафоры, pthread, сигналы) | `osfmk/vm/vm_user.c`, `osfmk/ipc/mach_msg.c`, `mach_kernelrpc.c`, `osfmk/kern/sync_sema.c`, `bsd/kern/pthread_*.c`, `kern_sig.c`, `ios7_compat.h`, патчи 0006/0009 | без них не работает userland iOS 6 (M3) | **да** (наследуются); включаются boot-args `ios7lab_vmabi=1 galaxys_ios6=1` |
| Commpage, VA 1 ГиБ, `-3` mach_absolute_time, `hw_lock` | `pmap.c`, `commpage.c`, `vm_param.h`, `traps_lo.s`, `hw_lock.s` | ABI ядра для userland, от железа не зависят | **да** |
| Трассировка лаборатории (`IOS7LAB ...` в логах) | `kern_exec.c`, `kern_exit.c`, `unix_syscalls.c`, `IOUserClient.cpp`, `model_dep.c`, `trap.c:611` | диагностика, частично под boot-args | да (пока полезно; убрать в release) |
| RAM-диск QEMU (`ios7lab_root_mb`) | `IOKitBSDInit.cpp`, `vfs_subr.c` | только по boot-arg | собирается, не используется |
| Железо RealView | `pe_realview.c`, `IOS7Lab{Display,HIDTouch,Pointer,PL181}.cpp`, их регистрация в `AppleARMPE.cpp` | PL111, PL181, PS/2, SP804, GIC QEMU | **нет** — исключены `!BOARD_CONFIG_S5PV210_GALAXYS` (0012) |

## Блоки `BOARD_CONFIG_QSD8250_LEO` (54 файла)

Leo-специфичное железо (MDP, SDCC, GPT/VIC Qualcomm, тач, HFS-логгер) и отладочные «фронтиры»
загрузки HD2 (`sched_prim.c`, `thread_act.c`, `IOService.cpp`, `debug.c`, `bsd_init.c`,
`arm_init.c`, `etimer.c`, `IOS7Leo*`) — для Galaxy S **нет**: таргет их не включает.

Исключения — архитектурные требования ARMv7, которых нет на пути ARMPBA8 (QEMU их прощает):

| Место | Что | Galaxy S |
| --- | --- | --- |
| `osfmk/arm/cpu.c` (CSSELR→CCSIDR) | `isb` между выбором уровня кэша и чтением геометрии | **да**, патч 0014 |
| `osfmk/arm/armv/vfp.s` (CPACR) | `isb` после включения cp10/cp11 | **да**, патч 0014 |
| `vfp.s`: снятие `D32DIS` (бит 30 CPACR) | на Cortex-A8 бит RAZ/WI, VFPv3-D32 есть | не нужно |
| `osfmk/arm/armv/cache.s:190` | на не-Leo пишет ACTLR бит 1 (L2EN на A8) | **проверить на железе** (U-Boot уже включил L2; запись в secure SVC допустима) |
| `machine_routines.c:313` | привязка процессора к IOKit | путь ARMPBA8, проверен в QEMU |

## Осталось проверить на телефоне (M5)
- ACTLR/L2 (выше); кеши и MMU в состоянии после U-Boot (контракт booter'а, M4).
- Частота PCLK_PSYS из регистров (`galaxys_s5pv210_timer.c` печатает её; есть `galaxys_pclk_hz=`).
- TTB по `topOfKernelData` locore не обнуляет — booter обязан обнулить 16 КиБ (у Leo это делает загрузчик).
