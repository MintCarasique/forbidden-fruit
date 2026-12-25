#!/bin/bash
# Runs what is said to the modem (galaxys_modem.h out of the patches, or from the directory $1) against a pretend modem.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_modem.h galaxys_hide.h
build_clang modem-test
"$T/modem-test"
