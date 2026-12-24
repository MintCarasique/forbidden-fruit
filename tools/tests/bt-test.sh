#!/bin/bash
# Runs the protocol part of Bluetooth (galaxys_bt.h out of the patches, or from the directory $1) between an iOS and a chip made of dice.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_bt.h
build_clang bt-test
"$T/bt-test"
