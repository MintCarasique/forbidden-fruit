#!/bin/bash
# Runs the lines between iOS and the terminal of the modem (galaxys_lines.h out of the patches, or from the directory $1) against pretend modems.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_lines.h galaxys_hide.h
build_clang lines-test
"$T/lines-test"
