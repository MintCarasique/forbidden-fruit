#!/bin/bash
# Runs every *-test.sh of this directory at the same time. One line for each; the whole output of those that failed.
#   run-all.sh [name...]   only these, e.g. run-all.sh sound sd; XNU_TREE=<xnu tree>: the kernel files of that tree (lib.sh)
cd "$(dirname "$0")" || exit 1
O="$(mktemp -d)"; trap 'rm -rf "$O"' EXIT
if [ $# = 0 ]; then set -- *-test.sh; set -- "${@%-test.sh}"; fi
for t in "$@"; do (s=$SECONDS; bash "$t-test.sh" > "$O/$t" 2>&1; echo $? > "$O/$t.rc"; echo $((SECONDS - s)) > "$O/$t.s") & done
wait
failed=0
for t in "$@"; do
  if [ "$(cat "$O/$t.rc")" = 0 ]; then printf 'ok %3s s  %-12s %s\n' "$(cat "$O/$t.s")" "$t" "$(tail -1 "$O/$t")"
  else failed=$((failed + 1)); printf 'FAILED    %s\n' "$t"; sed 's/^/    /' "$O/$t"; fi
done
echo "$# tests, $failed failed"
[ $failed = 0 ]
