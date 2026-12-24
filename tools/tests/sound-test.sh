#!/bin/bash
# Host test of the sound code (0111): galaxys_i2c.h and galaxys_sound.h out of the patches. Arguments go to the test.
source "$(dirname "$0")/lib.sh"
take "" galaxys_i2c.h galaxys_sound.h
build_gxx gnu++98 sound-test
"$T/sound-test" "$@"
