#!/bin/bash
# Host test of the touch packets and of the panel brightness: galaxys_touch_packet.h and galaxys_panel.h out of the patches,
# or from the xnu tree $1.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_touch_packet.h galaxys_panel.h
build_gxx gnu++98 touch-panel-test
"$T/touch-panel-test"
