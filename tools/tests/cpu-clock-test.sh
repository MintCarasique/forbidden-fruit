#!/bin/bash
# Host test of the change to 1 GHz (D-091): galaxys_cpu_clock.h, galaxys_charge.h and the chip model out of the patches.
source "$(dirname "$0")/lib.sh"
take "" galaxys_i2c.h galaxys_charge.h galaxys_charge_sim.h galaxys_cpu_clock.h
build_gxx gnu++98 cpu-clock-test
"$T/cpu-clock-test"
