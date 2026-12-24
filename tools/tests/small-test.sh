#!/bin/bash
# Host test of drawing at the panel's size (D-061): galaxys_shrink.h out of the patches, with userland/gleng/gx_small.h.
source "$(dirname "$0")/lib.sh"
take "" galaxys_shrink.h
build_gxx gnu++11 small-test -I"$REPO/userland/gleng"
"$T/small-test"
