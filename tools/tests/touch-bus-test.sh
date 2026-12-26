#!/bin/bash
# Host test of the touch panel's I2C bus by interrupts: galaxys_touch_bus.h out of the patches, or from the xnu tree $1.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_touch_bus.h
build_gxx gnu++98 touch-bus-test
"$T/touch-bus-test"
