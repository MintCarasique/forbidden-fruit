#!/usr/bin/env bash
# Docker-образ galaxys-ipsw-tools (xpwn). Запускать в WSL от root.
set -euo pipefail
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; HERE="$(cd "$(dirname "$0")" && pwd)"
CTX="$WORK/docker-ctx-ipsw"; rm -rf "$CTX"; mkdir -p "$CTX"
cp "$HERE/docker/Dockerfile.ipsw" "$CTX/Dockerfile"; cp "$HERE/docker/xpwn-readlink.patch" "$CTX/"
git -C "$WORK/src/planetbeing__xpwn" archive --prefix=xpwn/ HEAD | tar -x -C "$CTX"
docker build -t galaxys-ipsw-tools "$CTX" 2>&1 | tail -25
