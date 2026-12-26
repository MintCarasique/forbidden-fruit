#!/bin/bash
# Host test of the GL plugin's light mutexes and of its list of drawn targets (D-097): that part of userland/gleng/gx_services.c, with
# the computer's atomic addition instead of the phone's and POSIX semaphores instead of Mach's, under the thread sanitizer.
source "$(dirname "$0")/lib.sh"
tr -d '\r' < "$REPO/userland/gleng/gx_services.c" | awk '/^\/\* -+ mutexes \*\//{on=1} /^\/\* -+ application hints/{on=0} on' |
  awk '/^static inline int lock_add/{print "static inline int lock_add(int *at, int n) { return __sync_add_and_fetch(at, n); }"; skip=1} !skip{print} /^}/{skip=0}' > "$T/part.h"
grep -q 'KICKS(1' "$T/part.h" && ! grep -q ldrex "$T/part.h"
g++ -std=gnu++11 -fpermissive -w -O1 -g -fsanitize=thread -I"$T" -o "$T/gl-lock-test" "$HERE/gl-lock-test.cpp" -lpthread
setarch -R "$T/gl-lock-test"	# this sanitizer cannot live with every random layout
