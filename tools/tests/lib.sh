# Common part of the host tests, sourced by each *-test.sh. It gives them
#   HERE, REPO   this directory and the root of the repository
#   T            a directory for this run, removed at the end
#   take FROM NAME...   puts the named files of the kernel into $T. FROM is empty: out of patches/xnu, with every patch that touches
#                them; a file: that file; a directory: its files, or those of the xnu tree that it is
#   build_gxx STD NAME [option...]   builds NAME.cpp with g++ and both sanitizers and leaves the program as $T/NAME
#   build_clang NAME [option...]     the same with clang++-18, C++17, and the first finding of a sanitizer is an error
# With XNU_TREE=<xnu tree> in the environment an empty FROM means that tree: a test before the patches are exported (tools/xnu-patches.sh).
# Needs git, and g++ or clang-18 (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; REPO="$(cd "$HERE/../.." && pwd)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT

take() {
  local from="${1:-${XNU_TREE:-}}" name patch found include=(); shift
  if [ -f "$from" ]; then cp "$from" "$T/"; return; fi
  if [ -z "$from" ]; then
    from="$T/patched"; mkdir -p "$from"; git init -q "$from"
    for name in "$@"; do include+=("--include=*/$name"); done
    for patch in "$REPO"/patches/xnu/*.patch; do git -C "$from" apply --allow-empty "${include[@]}" "$patch"; done
  fi
  for name in "$@"; do
    found="$from/$name"
    [ -f "$found" ] || found="$(find "$from"/{iokit/Drivers,osfmk,pexpert,bsd} -name "$name" 2>/dev/null | head -1)"
    [ -n "$found" ] || { echo "$name is not in $from" >&2; return 1; }
    cp "$found" "$T/"
  done
}

build_gxx() {
  local std="$1" name="$2"; shift 2
  g++ -std="$std" -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -O1 -fsanitize=address,undefined \
      -I"$T" "$@" -o "$T/$name" "$HERE/$name.cpp"
}

build_clang() {
  local name="$1"; shift
  clang++-18 -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-unused-function \
      -I"$T" "$@" -o "$T/$name" "$HERE/$name.cpp"
}
