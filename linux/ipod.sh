#!/usr/bin/env bash
# iPod nano 7 on Linux.
#   sudo ./ipod.sh install         EVERYTHING in one go, NO backup: erase, flash, copy the apps
# Or one step at a time:
#   sudo ./ipod.sh backup          read-only: full image of the iPod, read twice and compared
#   sudo ./ipod.sh format          ERASES the iPod, makes it FAT32 (needs the backup)
#   sudo ./ipod.sh check           read-only: tests the DFU/recovery path, reports the model
#   sudo ./ipod.sh flash           installs the NanoApps firmware (needs FAT32 + backup)
#   sudo ./ipod.sh flash-stock     puts Apple's 1.1.2 firmware back
#   sudo ./ipod.sh restore-backup  writes the full backup image back (music, Mac format)
set -euo pipefail
here=$(cd "$(dirname "$(readlink -f "$0")")" && pwd)
SIZE=${IPOD_TEST_SIZE:-15798411264}; BS=4096; START=64
NANOAPPS_SHA=ca3b99edc1655ca8e899023063728a458d78247e9391480d2266d4b2c44d0d63
STOCK_SHA=87bd67e1ea8f693690920d53781ad82ab5005352a62bfda50909956606fffd0d
WIND3X_SHA=$(cat "$here/wInd3x.sha256" 2>/dev/null || true)   # written by build-flasher.sh
IMG=${IPOD_TEST_BACKUP:-$here/backup/ipod-full.img}
W=${IPOD_TEST_WIND3X:-$here/wInd3x}; T=${IPOD_TEST_IMAGE:-}
export XDG_DATA_HOME=$here/cache
die() { echo "STOPPED: $*" >&2; exit 1; }
sha() { sha256sum -- "$1" | cut -d' ' -f1; }
confirm() { local a; read -rp "Type $1 to continue: " a; [[ $a == "$1" ]] || die "not confirmed, nothing was written"; }
own() { [[ -z ${SUDO_USER:-} ]] || chown -R "$SUDO_USER:" "$@"; }

find_ipod() { # sets DEV and SER; refuses anything that is not exactly this kind of iPod
  if [[ -n $T ]]; then DEV=$T; SER=TEST; return; fi
  local n p found=()
  for n in $(lsblk -dnro NAME); do
    p=$(udevadm info -q property -n "/dev/$n" 2>/dev/null) || continue
    grep -qx 'ID_VENDOR_ID=05ac' <<<"$p" && grep -qx 'ID_MODEL_ID=1267' <<<"$p" && found+=("/dev/$n")
  done
  [[ ${#found[@]} == 1 ]] || die "expected exactly one iPod nano 7, found ${#found[@]}. Plug it in and wait for it to show as connected."
  DEV=${found[0]}
  SER=$(udevadm info -q property -n "$DEV" | sed -n 's/^ID_SERIAL_SHORT=//p')
  [[ $(blockdev --getsize64 "$DEV") == "$SIZE" ]] || die "$DEV has an unexpected size"
  [[ $(blockdev --getss "$DEV") == "$BS" ]] || die "$DEV has an unexpected block size"
}
apple_usb() { # one line per Apple USB device: product-id, port, device number, driver
  local d i drv
  for d in /sys/bus/usb/devices/*; do
    [[ $(cat "$d/idVendor" 2>/dev/null) == 05ac ]] || continue
    drv=none; for i in "$d"/*:1.0; do [[ -e $i/driver ]] && drv=$(basename "$(readlink "$i/driver")"); done
    echo "$(cat "$d/idProduct") $(basename "$d") $(cat "$d/devnum") $drv"
  done
}
recovery_id() { echo "$(cat /proc/sys/kernel/random/boot_id) $(apple_usb)"; }
in_recovery() { # still the very same USB connection that this script put into recovery mode for flashing
  [[ -z $T && -f $here/logs/recovery && $(apple_usb | wc -l) == 1 && $(cat "$here/logs/recovery") == "$(recovery_id)" ]]
}
unmount_all() {
  [[ -n $T ]] && return
  local n
  for n in $(lsblk -nrpo NAME "$DEV"); do
    while findmnt -rn -S "$n" >/dev/null; do umount "$n" || die "$n is in use, close anything using the iPod"; done
  done
}
layout() { # prints: mac | fat | half (our partition table, no FAT32 yet) | other
  python3 -I - "$1" "$START" "$BS" <<'P'
import struct,sys
d=open(sys.argv[1],'rb'); start=int(sys.argv[2]); bs=int(sys.argv[3]); s=d.read(bs)
if s[:2]==b'ER' and struct.unpack('>H',s[2:4])[0]==bs:
    d.seek(bs); n=1; i=0
    while i<n and i<62:
        e=d.read(bs)
        if e[:2]!=b'PM': break
        n,st=struct.unpack('>II',e[4:12])
        if e[48:80].split(b'\0')[0]==b'Apple_HFS' and st==start: print('mac'); sys.exit()
        i+=1
elif s[510:512]==b'\x55\xaa' and s[450]==0x0c and struct.unpack('<I',s[454:458])[0]==start:
    d.seek(start*bs); b=d.read(512)
    if b[82:87]==b'FAT32' and b[510:512]==b'\x55\xaa': print('fat'); sys.exit()
    print('half'); sys.exit()
print('other')
P
}
need_backup() {
  [[ ${NOBACKUP:-} == 1 ]] && return
  [[ -f $IMG && -f $IMG.ok ]] || die "no verified backup yet, run: sudo ./ipod.sh backup"
  [[ $(stat -c %s "$IMG") == "$SIZE" ]] || die "the backup has the wrong size"
  grep -qx "serial=$SER" "$IMG.ok" || die "the backup is from a different iPod"
}
enter_recovery() { # from DFU, using recovery files already in cache/
  [[ $(sha "$W") == "$WIND3X_SHA" || -n $T ]] || die "no flasher, or it changed since it was built: run ./build-flasher.sh"
  if [[ -z $T ]]; then
    lsusb -d 05ac:1267 >/dev/null || lsusb -d 05ac:1234 >/dev/null || die "no iPod nano 7 found"
    cat <<M

  Keep the iPod plugged in. Hold HOME and SLEEP/WAKE together, about 10 seconds,
  until the screen goes black and STAYS black, then let go.
  (An Apple logo means you held it too short or too long: just try again.)
  Waiting up to 3 minutes ...
M
    local i; for ((i=0;i<180;i++)); do lsusb -d 05ac:1234 >/dev/null && break; sleep 1; done
    lsusb -d 05ac:1234 >/dev/null || die "the iPod did not enter DFU mode. Nothing was written."
    [[ $(lsusb -d 05ac: | wc -l) == 1 ]] || die "unplug other Apple devices first. Nothing was written."
  fi
  mkdir -p "$here/logs"; LOG=$here/logs/$(date +%Y%m%d-%H%M%S)-prepare.log
  "$W" restore --prepare-only 2>&1 | tee "$LOG" || die "could not enter recovery mode. Nothing was written."
  grep -q 'interface=diskmode' "$LOG" && grep -q "bytes=$SIZE" "$LOG" && grep -q 'no device partitions were written' "$LOG" \
    || die "recovery mode did not identify the iPod as expected. Nothing was written."
  if grep -q 'Mid-2015' "$LOG"; then echo "MODEL: 2015"; elif grep -q '2012' "$LOG"; then echo "MODEL: 2012"; fi
  own "$here/logs"
}
do_flash() { # $1 = file, $2 = expected sha256, $3 = what it is
  [[ $(sha "$1") == "$2" ]] || die "$1 is damaged"
  [[ $(sha "$W") == "$WIND3X_SHA" || -n $T ]] || die "no flasher, or it changed since it was built: run ./build-flasher.sh"
  if in_recovery; then echo "The iPod is still in recovery mode, continuing from there. No buttons needed."
  else
    enter_recovery
    # The flasher now owns the USB connection, so there is no /dev/sdX on purpose.
    if [[ -z $T ]]; then
      [[ $(apple_usb) =~ ^1267\ [^\ ]+\ [0-9]+\ none$ ]] || die "the iPod is not where it should be after entering recovery mode. No firmware was written."
      recovery_id > "$here/logs/recovery"; own "$here/logs"
    fi
  fi
  echo; echo "About to write $3. Do NOT unplug or press anything until it finishes (a few minutes)."
  confirm FLASH
  [[ -n $T ]] || in_recovery || die "the iPod was disconnected. No firmware was written."
  local log=$here/logs/$(date +%Y%m%d-%H%M%S)-flash.log rc=0
  "$W" restore --firmware "$1" 2>&1 | tee "$log" || rc=1
  rm -f "$here/logs/recovery"; own "$here/logs"
  [[ $rc == 0 ]] && grep -q 'Resetting' "$log" && ! grep -q '^Error:' "$log" \
    || die "the write did NOT finish. Leave the iPod plugged in, press nothing, and read $log"
  echo "FLASHED. The iPod now restarts."
}

[[ $EUID == 0 || -n $T ]] || die "run it with sudo"
case ${1:-} in
install)
  export NOBACKUP=1; me=$(readlink -f "$0")
  if in_recovery; then "$me" flash; else
  find_ipod
  if [[ $(layout "$DEV") == fat ]]; then echo "Already FAT32, skipping the erase."; else "$me" format; fi
  cat <<M

  Now unplug the iPod and restart it: hold HOME and SLEEP/WAKE until the Apple logo appears, then let go.
  When it has started normally (no music is expected), plug it back in and wait a few seconds.
  If it does NOT start normally, press Ctrl+C here and see the troubleshooting page.
M
  read -rp "Press Enter when it has started and is plugged in: " _
  "$me" flash; fi
  [[ -z $T ]] || exit 0
  echo "Waiting for the iPod to restart and show up as a drive (unplug and replug it if it only charges) ..."
  for ((i=0;i<300;i++)); do
    n=$(lsblk -dnro NAME,MODEL | awk '$2=="iPod"{print $1; exit}')
    [[ -n $n && -b /dev/${n}1 && $(blkid -o value -s TYPE "/dev/${n}1") == vfat ]] && break; n=; sleep 1
  done
  [[ -n $n ]] || die "firmware is installed, but the drive did not appear. Plug it in and run copy-to-ipod.sh"
  sleep 5; find_ipod; unmount_all; m=$(mktemp -d); mount "${DEV}1" "$m"
  c=0; IPOD_TEST_DIR=$m "$here/copy-to-ipod.sh" || c=1
  umount "$m"; rmdir "$m"; [[ $c == 0 ]] || die "copying failed; the firmware is installed, run copy-to-ipod.sh again"
  eject "$DEV" || true; echo "ALL DONE. Unplug the iPod: the new apps should be on its Home screen.";;
backup)
  find_ipod
  if [[ -e $IMG.ok ]]; then need_backup; echo "Already backed up and verified: $IMG"; exit 0; fi
  mkdir -p "$(dirname "$IMG")"
  (( $(df -B1 --output=avail "$(dirname "$IMG")" | tail -1) > SIZE + 2000000000 )) || die "not enough free disk space (needs 18 GB)"
  unmount_all; echo "Reading the whole iPod. This only reads. Expect roughly 10-20 minutes."
  dd if="$DEV" of="$IMG" bs=4M iflag=fullblock conv=fsync status=progress
  [[ $(stat -c %s "$IMG") == "$SIZE" ]] || die "backup is incomplete"
  [[ -n $T ]] || blockdev --flushbufs "$DEV"
  echo "Reading it again to compare ..."; cmp "$DEV" "$IMG" || die "the two reads differ; do not continue"
  printf 'serial=%s\nsha256=%s\n' "$SER" "$(sha "$IMG")" > "$IMG.ok"; own "$(dirname "$IMG")"
  echo "BACKUP OK: $IMG";;
format)
  find_ipod; need_backup; l=$(layout "$DEV")
  [[ $l == mac || $l == fat || $l == half ]] || die "the iPod's layout is not one this script knows ($l). This run wrote nothing."
  [[ $l != half ]] || echo "An earlier erase was interrupted; finishing it."
  echo "This ERASES everything on the iPod ($DEV, currently: $l). Backup: $([[ ${NOBACKUP:-} == 1 ]] && echo NONE || echo "$IMG")"; confirm ERASE; unmount_all
  python3 -I - "$DEV" "$SIZE" "$START" "$BS" <<'P'
import os,struct,sys
dev,size,start,bs=sys.argv[1],*map(int,sys.argv[2:]); n=size//bs
f=os.open(dev,os.O_RDWR|os.O_EXCL if dev.startswith('/dev/') else os.O_RDWR)
os.pwrite(f,bytes(start*bs),0); os.pwrite(f,bytes(1<<20),size-(1<<20))
m=bytearray(bs); m[446:462]=struct.pack('<B3sB3sII',0x80,b'\xfe\xff\xff',0x0c,b'\xfe\xff\xff',start,n-start); m[510:512]=b'\x55\xaa'
os.pwrite(f,bytes(m),0); os.fsync(f); os.close(f)
P
  mkfs.vfat -I --mbr=n -F 32 -S $BS -s 4 -h $START -n IPOD --offset=$START "$DEV" $(( (SIZE - START*BS) / 1024 )) >/dev/null
  sync; [[ -n $T ]] || { blockdev --flushbufs "$DEV"; blockdev --rereadpt "$DEV" || true; udevadm settle; }
  [[ $(layout "$DEV") == fat ]] || die "the new layout did not read back correctly"
  if [[ -z $T ]]; then unmount_all; [[ -b ${DEV}1 ]] || die "the new partition did not appear"; fsck.vfat -n "${DEV}1" || die "the new filesystem has errors"; eject "$DEV" || true; fi
  echo "FORMATTED as FAT32.";;
check) enter_recovery; echo "CHECK OK, nothing was written. To leave: hold HOME and SLEEP/WAKE until the Apple logo appears.";;
flash)
  if ! in_recovery; then find_ipod; need_backup; [[ $(layout "$DEV") == fat ]] || die "the iPod is not FAT32 yet, run: sudo ./ipod.sh format"; fi
  do_flash "$here/firmware/Firmware.MSE" "$NANOAPPS_SHA" "the NanoApps firmware";;
flash-stock) do_flash "$here/firmware/stock/Firmware.MSE" "$STOCK_SHA" "Apple's original 1.1.2 firmware";;
restore-backup)
  find_ipod; need_backup; [[ $(sha "$IMG") == "$(sed -n 's/^sha256=//p' "$IMG.ok")" ]] || die "the backup file is damaged"
  echo "This replaces everything on $DEV with the backup."; confirm RESTORE; unmount_all
  dd if="$IMG" of="$DEV" bs=4M conv=fsync,notrunc status=progress
  [[ -n $T ]] || blockdev --flushbufs "$DEV"
  cmp "$IMG" "$DEV" || die "the restored data does not match"; echo "RESTORED."; [[ -n $T ]] || eject "$DEV" || true;;
*) sed -n '2,11p' "$0"; exit 1;;
esac
