#!/bin/bash
# Runs the layout of camera pictures (galaxys_planar.h out of the patches, or from the directory $1) on a PC.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_planar.h
build_clang planar-test
"$T/planar-test"
