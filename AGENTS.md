# Rules for the executor (agent)

Project: a research port of XNU + iOS 6.1.3 (iPhone 4) to the Samsung Galaxy S GT-I9000.
What to do and in what order: [docs/PLAN.md](docs/PLAN.md). Why: [docs/DECISIONS.md](docs/DECISIONS.md).

## Before starting a session
1. Read `docs/PLAN.md` (section 0 is mandatory) and the latest entries of `docs/JOURNAL.md`.
2. Take the next open task from "Next tasks", or the one the owner named.

## Hard prohibitions
- Do not commit proprietary Apple material: IPSW, rootfs, kernelcache, dyld_shared_cache, DeviceTree/Image3
  from Apple devices, decryption keys. All of it lives in `local/` (in `.gitignore`).
- Do not modify `references/` (the reference). Changes to xnu go as patches in `patches/xnu/` (one per subject, edited with
  `tools/xnu-patches.sh`, D-049), work happens in `work/`.
- Never flash or erase anything on the device yourself. Commands for `heimdall`, `dd`, writes to OneNAND/
  EFS are only given to the owner as instructions, with an explicit warning. Never touch SPL/IBL/PBL/SBL.
- Do not publish (push, PR, posts) unless the owner asks.

## How to work
- One milestone = the smallest observable result. Put the log/screenshot/hash in `docs/logs/` or `docs/hw/logs/`.
- A static check (it built, `otool` shows a Mach-O) is not proof that it runs. Be honest:
  "built", "ran in QEMU", "ran on the phone".
- After every working step, add an entry to `docs/JOURNAL.md`: date, what was done, how it was checked, what
  does not work, next step.
- Every architectural decision or deviation from the plan gets a new `D-NNN` entry in `docs/DECISIONS.md`.
- **[DECISION]** and **[HUMAN]** items in the plan: stop and ask the owner.
- The owner's host is Windows 11. Build scripts target Docker (a Linux container), run from
  PowerShell or WSL. Pin every external repository to a commit.
- Everything in git is written in English: docs, journal, decisions, code comments, commit messages.
- Commits are small, one task each, with no extra authorship lines.
