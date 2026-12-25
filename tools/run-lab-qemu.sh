#!/usr/bin/env bash
# Run the QEMU lab: realview-pb-a8, serial console -> file. Run in WSL.
#   run-lab-qemu.sh [tree=hd2] [seconds=120] [boot-args...]
#   STOP_RE=<regex> - stop QEMU as soon as the line appears in the log (default: panic/KDP);
#     STOP_DELAY=<sec> - how long to keep running after the match (default 3).
#     SECS stays the ceiling. Example: STOP_RE="ReportCrash|panic\\("
#   SD=<image> - attach an SD card (PL181), e.g. $WORK/apple/labroot/sd-ios6.img (M3)
#   SDFMT=qcow2 - SD image in qcow2 (a throwaway overlay over the clean raw image, see JOURNAL 2026-12-20)
#   MUX=<port> - the second serial port on this TCP port of 127.0.0.1: usbmux of the kernel (galaxys_usb=1), for tools/galaxys-usb.py --lab
#   BT=<port> - the third serial port on this TCP port: the Bluetooth chip (galaxys_bt=1), played by tools/tests/bt-chip.py
#   AT=<port> - the fourth serial port on this TCP port: the terminal of the modem (galaxys_modem=8), played by tools/tests/at-modem.py
#   MON=<unix socket> - QEMU monitor on a socket (screenshot: tools/lab-screendump.sh <socket> <out.png>)
set -u
TREE="${1:-hd2}"; SECS="${2:-120}"; shift 2 2>/dev/null || true
ARGS="${*:-rd=md0 debug=0x16e serial=3 -v symbolicate_panics=1}"
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; LAB="$WORK/lab-$TREE"
OUT="$WORK/logs/qemu-$TREE-$(date +%Y%m%d-%H%M%S)-$$.log"; mkdir -p "$WORK/logs"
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
  -kernel "$LAB/GenericBooter/uImage" -append "$ARGS" -serial "file:$OUT" ${MUX:+-serial tcp:127.0.0.1:$MUX,server=on,wait=off} \
  ${BT:+$([ -n "${MUX:-}" ] || echo "-serial null") -serial tcp:127.0.0.1:$BT,server=on,wait=off,nodelay=on} \
  ${AT:+$([ -n "${MUX:-}${BT:-}" ] || echo "-serial null") $([ -n "${BT:-}" ] || echo "-serial null") -serial tcp:127.0.0.1:$AT,server=on,wait=off,nodelay=on}
echo "qemu exit $? (124 = timeout)"; ln -sf "$OUT" "$WORK/logs/qemu-$TREE-last.log"
tail -c 4000 "$OUT"
