#!/bin/bash
# Runs the way of a file through a FAT32 table (galaxys_fat.h out of the patches, or from the directory $1) against files laid out by chance.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_fat.h
build_clang fat-test
"$T/fat-test"
