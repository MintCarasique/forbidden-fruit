#!/bin/bash
# Host test of the panel clock (D-057): galaxys_panel_clock.h out of the patches, against simulated panels.
source "$(dirname "$0")/lib.sh"
take "" galaxys_panel_clock.h
build_gxx gnu++11 panel-clock-test
"$T/panel-clock-test"
