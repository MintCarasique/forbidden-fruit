#!/bin/bash
# The answers for wifid (galaxys_air.h out of the patches, or $1), on the host
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_air.h
c++ -std=c++11 -g -O1 -fsanitize=address,undefined -fno-sanitize-recover -Wall -Wextra -I "$T" -o "$T/air-test" "$HERE/air-test.cpp"
"$T/air-test"
