#!/usr/bin/env bash
# Собирает Docker-образ galaxys-darwin-toolchain. Запускать в WSL (Ubuntu) от root.
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"
HERE="$(cd "$(dirname "$0")" && pwd)"
CTX="$WORK/docker-ctx"
rm -rf "$CTX"; mkdir -p "$CTX"
cp "$HERE/docker/Dockerfile" "$CTX/"
git -C "$WORK/src/darwin-on-arm__darwin-sdk" archive --prefix=darwin-sdk/ HEAD | tar -x -C "$CTX"
docker build -t galaxys-darwin-toolchain "$CTX" 2>&1 | tee "$WORK/toolchain-image.log"
