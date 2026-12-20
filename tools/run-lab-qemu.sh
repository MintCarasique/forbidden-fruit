#!/usr/bin/env bash
# Запуск QEMU-лаборатории: realview-pb-a8, серийная консоль -> файл. Запускать в WSL.
#   run-lab-qemu.sh [tree=hd2] [seconds=120] [boot-args...]
#   STOP_RE=<regex> — остановить QEMU, как только строка появится в логе (по умолчанию паника/KDP);
#     STOP_DELAY=<сек> — сколько ещё дать поработать после совпадения (по умолчанию 3).
#     SECS остаётся потолком. Пример: STOP_RE="ReportCrash|panic\\("
#   SD=<образ> — подключить SD-карту (PL181), напр. $WORK/apple/labroot/sd-ios6.img (M3)
#   SDFMT=qcow2 — образ SD в qcow2 (одноразовый оверлей поверх чистого raw, см. JOURNAL 2026-12-20)
#   MON=<unix-сокет> — монитор QEMU на сокете (снимок экрана: tools/lab-screendump.sh <сокет> <out.png>)
set -u
TREE="${1:-hd2}"; SECS="${2:-120}"; shift 2 2>/dev/null || true
ARGS="${*:-rd=md0 debug=0x16e serial=3 -v symbolicate_panics=1}"
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; LAB="$WORK/lab-$TREE"
OUT="$WORK/logs/qemu-$TREE-$(date +%Y%m%d-%H%M%S).log"; mkdir -p "$WORK/logs"
echo "boot-args: $ARGS"; echo "log: $OUT"
STOP_RE="${STOP_RE:-panic\\(|Waiting for remote debugger|recursive abort}"
: > "$OUT"
MONARG=none; [ -n "${MON:-}" ] && { rm -f "$MON"; MONARG="unix:$MON,server,nowait"; }
( while sleep 5; do
    if grep -aqE "$STOP_RE" "$OUT" 2>/dev/null; then sleep "${STOP_DELAY:-3}"; pkill -f "qemu-system-arm.*$OUT"; echo "stop: matched '$STOP_RE'"; break; fi
    pgrep -f "qemu-system-arm.*$OUT" >/dev/null || break
  done ) &
timeout "$SECS" qemu-system-arm -machine realview-pb-a8 -m 512 -nographic -monitor "$MONARG" \
  ${SD:+-drive if=sd,format=${SDFMT:-raw},file=$SD} \
  -kernel "$LAB/GenericBooter/uImage" -append "$ARGS" -serial "file:$OUT"
echo "qemu exit $? (124 = timeout)"; ln -sf "$OUT" "$WORK/logs/qemu-$TREE-last.log"
tail -c 4000 "$OUT"
