#!/bin/bash
# The kernel patches as a git repository, one commit per patch. Run in WSL (Linux file system, no CRLF conversion).
#   xnu-patches.sh import <dir>   make <dir>: the unpatched xnu (tag "base") and patches/xnu on top (branch "galaxys")
#   xnu-patches.sh export <dir>   write patches/xnu from the commits base..HEAD of <dir>
#   xnu-patches.sh check          import into a temporary directory, export again, compare
# To change a patch: commit with "git commit --fixup=<commit>", then "git rebase -i --autosquash base", then export.
# The first line of a commit message is the name of the patch file (without the number), the rest is its description.
set -euo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
g() { git -c core.autocrlf=false -c core.safecrlf=false -c user.name=galaxys -c user.email=galaxys@localhost "$@"; }

import() {      # <dir> <directory with patches>
  [ ! -e "$1" ] || { echo "$1 exists"; exit 1; }
  mkdir -p "$1"
  g -C "$REPO/references/xnu-hd2" archive --format=tar HEAD:xnu | tar -xf - -C "$1"
  cd "$1"; g init -q .; g config core.autocrlf false; g symbolic-ref HEAD refs/heads/galaxys
  g add -A -f; g commit -q -m base; g tag base
  for p in "$2"/*.patch; do
    patch -p1 --batch --quiet --no-backup-if-mismatch < "$p"
    n="$(basename "$p" .patch)"
    { echo "${n#*-}"; echo; sed '/^---$/,$d; 1s/^Subject: //' "$p"; } > .git/message
    g add -A -f; g commit -q --cleanup=verbatim -F .git/message
  done
}

export_to() {   # <dir> <directory for the patches>
  cd "$1"; i=0
  for c in $(g rev-list --reverse base..HEAD); do
    i=$((i + 1)); n="$(g log -1 --format=%s "$c")"
    { printf 'Subject: '; g log -1 --format=%B "$c" | sed '1,2d' | sed -e :a -e '/^\n*$/{$d;N;ba' -e '}'; echo ---
      g diff --no-renames --no-ext-diff --no-color --full-index --diff-algorithm=myers "$c~1" "$c"; } > "$2/$(printf %04d $i)-$n.patch"
  done
  echo "$i patches"
}

case "${1:-}" in
  import) import "${2:?directory}" "$REPO/patches/xnu"; g log --oneline base..HEAD | cat ;;
  export) rm -f "$REPO"/patches/xnu/*.patch; export_to "${2:?directory}" "$REPO/patches/xnu" ;;
  check)  T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT; mkdir "$T/out"
          ( import "$T/tree" "$REPO/patches/xnu" ); ( export_to "$T/tree" "$T/out" )
          diff -r "$REPO/patches/xnu" "$T/out" && echo "the patches survive import and export unchanged" ;;
  *) sed -n '2,9p' "$0"; exit 2 ;;
esac
