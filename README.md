# forbidden-fruit: iOS 6.1.3 on the Samsung Galaxy S (GT-I9000)

A long-term research port: XNU + the 32-bit iPhone 4 userland (iOS 6.1.3, 10B329) on the
Samsung Galaxy S GT-I9000 (S5PV210 / Hummingbird, Cortex-A8).

Inspirations: [xnu-hd2](https://github.com/Garysss123/xnu-hd2) (iOS 7 on the HTC HD2, 2026-10) and
[iOS on iPod nano](https://github.com/nfzerox/iOSOniPodNano) (iPhone OS 1–10 on the iPod nano 7G, 2026-11).

**Status (2026-12-21):** the kernel boots on the phone from microSD and iOS 6 userland reaches the
Setup screen (slide to unlock, language list); the touchscreen and battery work. Audio is missing, so
mediaserverd and SpringBoard restart in a loop (D-035, in progress). The full history is in
[docs/JOURNAL.md](docs/JOURNAL.md), the detailed spec in `docs/PLAN.md`, the agent rules in `AGENTS.md`,
build instructions in [docs/build.md](docs/build.md).

## Target

- Device: GT-I9000 (galaxysmtd), Samsung S5PV210, Cortex-A8 1 GHz, 512 MB RAM,
  480×800 Super AMOLED (FIMD + s6e63m0 panel), PowerVR SGX540, OneNAND (bootloaders, EFS) + moviNAND 8/16 GB, microSD.
- OS: **iOS 6.1.3, build 10B329, iPhone 4 (iPhone3,1 / N90AP), armv7**; rationale in
  [docs/DECISIONS.md](docs/DECISIONS.md).
- Base: the XNU port `xnu-hd2` (target `QSD8250_LEO`, ARMv7 Thumb); SoC board code modelled on
  `pe_s5l8930x.c` (Apple A4, a relative of the S5PV210), see D-004.
- Bootloader: U-Boot aries (already boots from microSD); fallback path SBL/Heimdall.
- Not goals of the first stage: telephony, GPU acceleration, App Store, everyday usability.

## Layout

| Path | What it is |
| --- | --- |
| `AGENTS.md` | rules for the executor (agent) |
| `docs/PLAN.md` | detailed spec: milestones M0.5–M9, hardware map, boot contract, risks |
| `docs/DECISIONS.md` | log of decisions taken (version, build, hardware) |
| `docs/JOURNAL.md` | chronological progress journal |
| `docs/build.md` | how to build the toolchain, the kernel and the QEMU lab |
| `booter/` | the Galaxy S booter (platform code, device tree) |
| `tools/`, `patches/` | build scripts and patches to xnu-hd2 |
| `references/xnu-hd2/` | clone of the reference XNU port for the HD2 (branch `xnu/hd2-source`) |
| `references/linux-s5pv210/` | mainline DTS for the Galaxy S (hardware map, addresses, interrupts) |

`references/xnu-hd2/` is not in git (an external clone with its own git, see `.gitignore`); the DTS files in
`references/linux-s5pv210/` are kept in the repository (GPL-2.0, from mainline Linux).

## Working rules

- Proprietary Apple components (IPSW, userland, dumps) are never committed: only our own code,
  scripts and references. For local experiments they live outside git.
- Before any flashing: back up EFS/IMEI (lives in OneNAND) and the original Android image.
- U-Boot and everything else live on microSD; the KERNEL partition is touched only deliberately.
- Every step is recorded in `docs/JOURNAL.md`: what was done, how it was checked, what does not work.
