#!/bin/bash
# Runs the light and proximity code (galaxys_light.h and galaxys_i2c.h out of the patches, or from the directory $1) against a model of the chip.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_light.h galaxys_hid_event.h galaxys_i2c.h
build_clang light-test
"$T/light-test"
