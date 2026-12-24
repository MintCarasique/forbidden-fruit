#!/bin/bash
# Runs the part that decides what wakes the phone (galaxys_sleep.h out of the patches, or from the directory $1) on the host.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_sleep.h
build_clang sleep-test
"$T/sleep-test"
