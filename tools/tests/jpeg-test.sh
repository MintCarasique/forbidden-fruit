#!/bin/bash
# Runs the maker of JPEG files (galaxys_jpeg.h out of the patches, or from the directory $1) on a PC. $2: where to leave the files for a look.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_jpeg.h galaxys_planar.h
build_clang jpeg-test
"$T/jpeg-test" "${2:-}"
