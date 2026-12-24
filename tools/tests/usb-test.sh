#!/bin/bash
# Runs the USB controller code (galaxys_usb.h out of the patches, or from the directory $1) against a model of the DWC2 core and a computer.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_usb.h
build_clang usb-test
"$T/usb-test"
