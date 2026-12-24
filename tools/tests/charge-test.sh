#!/bin/bash
# Host test of the battery charge code (0090): galaxys_charge.h and the chip model out of the patches.
source "$(dirname "$0")/lib.sh"
take "" galaxys_i2c.h galaxys_charge.h galaxys_charge_sim.h
build_gxx gnu++98 charge-test
"$T/charge-test"
