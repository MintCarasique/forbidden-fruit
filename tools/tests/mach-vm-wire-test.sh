#!/bin/bash
# Host test of the mach_vm_* translator (D-067): galaxys_mach_vm_wire.h out of the patches.
source "$(dirname "$0")/lib.sh"
take "" galaxys_mach_vm_wire.h
gcc -std=gnu99 -Wall -Wextra -O1 -fsanitize=address,undefined -I"$T" -o "$T/mach-vm-wire-test" "$HERE/mach-vm-wire-test.c"
"$T/mach-vm-wire-test"
