#!/usr/bin/env bash
# Builds Doom, My Videos and Themes into ../prebuilt/*.zip. Needs podman (or ENGINE=docker) and internet the first time.
set -euo pipefail; cd "$(dirname "$0")"; E=${ENGINE:-podman}; mkdir -p .work ../prebuilt
V=31946cd88c9f54d0fd9f0f5517c1e78a2f99138e   # the NanoApps version these apps were made for
if ! git -C .work/NanoApps rev-parse -q --verify $V >/dev/null 2>&1; then
  git init -q .work/NanoApps; git -C .work/NanoApps fetch -q --depth 1 https://github.com/nfzerox/NanoApps.git $V
fi
git -C .work/NanoApps checkout -q $V
$E build -q -t nano-guide-apps -f Containerfile . >/dev/null
$E run --rm --security-opt label=disable -v "$(cd .. && pwd)":/w nano-guide-apps bash /w/apps/build-inside.sh
