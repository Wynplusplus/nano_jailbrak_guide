#!/usr/bin/env bash
# Downloads the NanoApps firmware and app folders and checks them.   ./get-firmware.sh [--stock]
# --stock also fetches Apple's original 1.1.2 firmware, for going back.
set -euo pipefail; cd "$(dirname "$0")"; mkdir -p firmware ../to-ipod
B=https://github.com/nfzerox/NanoApps/releases/download/build-31946cd88c9f54d0fd9f0f5517c1e78a2f99138e
ok() { [[ -f firmware/$1 ]] && echo "$2  firmware/$1" | sha256sum -c --status; }
get() { # name, address, sha256: resumes after a dropped connection
  local i; for i in 1 2 3 4 5 6 7 8; do
    ok "$1" "$3" && { echo "$1: OK"; return; }
    curl -fL -C - --connect-timeout 20 --speed-limit 1000 --speed-time 30 --progress-bar -o "firmware/$1" "$2" || true
  done
  ok "$1" "$3" && { echo "$1: OK"; return; }
  echo "STOPPED: $1 is incomplete or damaged. Run this again; if that does not help, delete firmware/$1 first." >&2; exit 1; }
# The Firmware.MSE inside the 2012 and 2015 packages is the same file, so one download covers both.
get NanoApps.ipsw $B/NanoApps-2015-Model.ipsw fd1e491ce0c1c38141dde5d9c072c6a59211996e16b3f98bbaabb0e5327b899c
get NanoApps-disk.zip $B/NanoApps-disk.zip 801250458382459f5bbfd694175c6c0a49da6c5f06049225fac1686efae78885
unzip -qo firmware/NanoApps.ipsw Firmware.MSE -d firmware; echo "ca3b99edc1655ca8e899023063728a458d78247e9391480d2266d4b2c44d0d63  firmware/Firmware.MSE" | sha256sum -c -
unzip -qo firmware/NanoApps-disk.zip -d ../to-ipod
if [[ ${1:-} == --stock ]]; then
  get stock.ipsw http://appldnld.apple.com/ipod/sbml/osx/bundles/031-59796-20160525-8E6A5D46-21FF-11E6-89D1-C5D3662719FC/iPod_1.1.2_39A10023.ipsw 960d570aa073f278f21b2c99d1aa3601ef136539353492b71cc71f462870a252
  mkdir -p firmware/stock; unzip -qo firmware/stock.ipsw Firmware.MSE -d firmware/stock; echo "87bd67e1ea8f693690920d53781ad82ab5005352a62bfda50909956606fffd0d  firmware/stock/Firmware.MSE" | sha256sum -c -
fi
echo "Ready. App folders are in $(cd ../to-ipod && pwd)"
