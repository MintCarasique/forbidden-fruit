#!/bin/bash
# Host test of the panel buffers (D-059): galaxys_flip.h out of the patches, against simulated panels.
source "$(dirname "$0")/lib.sh"
take "" galaxys_flip.h
build_gxx gnu++11 flip-test
"$T/flip-test"
