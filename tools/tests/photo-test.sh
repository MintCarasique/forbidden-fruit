#!/bin/bash
# Runs the lens and the photograph in full size (galaxys_photo.h out of the patches, or from the directory $1) against a model of the camera, and
# files made by galaxys_jpeg.h.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_photo.h galaxys_photo_scene.h galaxys_camera_talk.h galaxys_camera.h galaxys_jpeg.h galaxys_planar.h
build_clang photo-test
"$T/photo-test"
