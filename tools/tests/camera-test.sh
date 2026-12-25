#!/bin/bash
# Runs what the camera driver computes (galaxys_camera.h and galaxys_i2c.h out of the patches, or from the directory $1) against a model of the camera.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_camera.h galaxys_i2c.h
build_clang camera-test
"$T/camera-test"
