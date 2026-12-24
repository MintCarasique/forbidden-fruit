#!/bin/bash
# Runs the part of the Wi-Fi driver that talks to the chip (galaxys_wifi_chip.h out of the patches, or $1) against a model of controller and chip.
source "$(dirname "$0")/lib.sh"
if [ -z "${1:-}" ]; then take "" galaxys_wifi_chip.h GalaxySWiFi.cpp
else take "$1" galaxys_wifi_chip.h; cp "$(dirname "$1")/GalaxySWiFi.cpp" "$T/" 2>/dev/null || true; fi
# GPH2 and GPH3 are the buttons and the card detect of this phone (0133 held Home down for ever)
if [ -f "$T/GalaxySWiFi.cpp" ] && sed 's|/\*.*\*/||' "$T/GalaxySWiFi.cpp" | grep -nE 'GPH[0-9] *=|(pin|level)\(GPH|0xC[46]0'; then echo "wifi-test: the driver touches pins of the buttons"; exit 1; fi
build_clang wifi-test -Wno-misleading-indentation
"$T/wifi-test" ${VERBOSE:+-v}
