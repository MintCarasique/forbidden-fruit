#!/bin/bash
# Runs the phone's side of usbmux (galaxys_usbmux.h out of the patches, or from the directory $1) against a strict computer's side.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_usbmux.h
build_clang usbmux-test
"$T/usbmux-test"
