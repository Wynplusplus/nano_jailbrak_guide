#!/usr/bin/env bash
# Copies everything in ../to-ipod onto a jailbroken (FAT32) iPod. Only adds/updates files. No sudo needed.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); src=${TO_IPOD:-$here/../to-ipod}
die() { echo "STOPPED: $*" >&2; exit 1; }
[[ -d $src/Apps ]] || die "nothing to copy yet: run ./get-firmware.sh"
if [[ -n ${IPOD_TEST_DIR:-} ]]; then mnt=$IPOD_TEST_DIR; else
  mapfile -t disks < <(lsblk -dnro NAME,MODEL | awk '$2=="iPod"{print $1}')
  [[ ${#disks[@]} == 1 ]] || die "expected exactly one connected iPod, found ${#disks[@]}"
  part=$(lsblk -nrpo NAME,FSTYPE "/dev/${disks[0]}" | awk '$2=="vfat"{print $1; exit}')
  [[ -n $part ]] || die "the iPod is not FAT32 yet, or is still ejected (unplug and replug it)"
  mnt=$(lsblk -nro MOUNTPOINT "$part"); if [[ -z $mnt ]]; then udisksctl mount -b "$part" >/dev/null; mnt=$(lsblk -nro MOUNTPOINT "$part"); fi
  mnt=$(printf '%b' "$mnt")
fi
[[ -w $mnt ]] || die "$mnt is not writable"
need=$(du -sm "$src" | cut -f1); free=$(df -m --output=avail "$mnt" | tail -1)
(( free > need + 50 )) || die "needs $need MB, only $free MB free"
echo "Copying $need MB to $mnt ..."
# keep anything you changed in Data (saves, notes); refresh programs and the boot menu
for d in Data ISO iOS; do [[ ! -d $src/$d ]] || cp -r --no-preserve=all --update=none "$src/$d" "$mnt/"; done
for d in Apps Library EFI; do [[ ! -d $src/$d ]] || cp -r --no-preserve=all "$src/$d" "$mnt/"; done
sync -f "$mnt"; bad=0
for d in Apps Library EFI Data/Doom; do [[ -d $src/$d ]] || continue; diff -rq "$src/$d" "$mnt/$d" | grep -v "^Only in $mnt" && bad=1; done
[[ $bad == 0 ]] || die "some files did not verify; run this again"
echo "Done and verified. Now EJECT the iPod and wait until its screen says it can be unplugged."
