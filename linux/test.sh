#!/usr/bin/env bash
# Tests ipod.sh on image files with a stub flasher. Touches no device.
cd "$(dirname "$0")" || exit 1; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT; fail=0
mac() { python3 -I - "$1" "$2" <<'P'
import struct,sys,os
size=int(sys.argv[2]); f=open(sys.argv[1],'wb'); f.truncate(size); n=size//4096
f.write(struct.pack('>2sHI',b'ER',4096,n))
for i,(c,s,nm,ty) in enumerate([(62,1,b'partition map',b'Apple_partition_map'),(n-64,64,b'disk',b'Apple_HFS')]):
    f.seek(4096*(1+i)); f.write(struct.pack('>2sHIII',b'PM',0,2,s,c)+nm.ljust(32,b'\0')+ty.ljust(32,b'\0'))
f.seek(64*4096+1024); f.write(b'H+'); f.seek(size-1024); f.write(b'H+'); f.seek(size//2); f.write(os.urandom(1<<20))
P
}
expect() { local want=$1 name=$2; shift 2; out=$("$@" 2>&1); rc=$?; if grep -qF -- "$want" <<<"$out"; then echo "ok   $name"; else echo "FAIL $name (rc=$rc): $out"; fail=1; fi; }
run() { local in=$1; shift; IPOD_TEST_IMAGE=$t/d.img IPOD_TEST_BACKUP=$t/b/b.img IPOD_TEST_WIND3X=$t/w IPOD_TEST_SIZE=$S ./ipod.sh "$@" <<<"$in"; }
stub() { cat > "$t/w" <<X
#!/bin/sh
case "\$*" in *prepare-only*) echo 'Found device device="Nano 7G (Mid-2015)" interface=diskmode'; echo "bytes=$1"; echo 'no device partitions were written';;
*) echo "\$*" >> $t/writes; echo 'Writing firmware...'; $2;; esac
X
chmod +x "$t/w"; }
S=$((600<<20)); mac "$t/d.img" $S; cp "$t/d.img" "$t/orig"; stub $S 'echo Resetting...'
expect "no verified backup" "format needs a backup" run ERASE format
expect "BACKUP OK" "backup" run "" backup
cmp -s "$t/orig" "$t/d.img" && echo "ok   backup left the disk alone" || { echo FAIL; fail=1; }
expect "not FAT32 yet" "flash refuses Mac layout" run FLASH flash
expect "not confirmed" "format needs ERASE" run yes format
cmp -s "$t/orig" "$t/d.img" && echo "ok   refusals wrote nothing" || { echo FAIL; fail=1; }
expect "FORMATTED" "format" run ERASE format
expect "not confirmed" "flash needs FLASH" run no flash
[[ ! -e $t/writes ]] && echo "ok   no flash without confirmation" || { echo FAIL; fail=1; }
expect "FLASHED" "flash" run FLASH flash
expect "FLASHED" "flash-stock" run FLASH flash-stock
[[ $(wc -l < "$t/writes") == 2 ]] && cat "$t/writes" || { echo "FAIL write count"; fail=1; }
stub $S 'echo Error: sending chunk; exit 1'; expect "did NOT finish" "failed write is reported" run FLASH flash
stub 123 true; : > "$t/writes"; expect "did not identify" "wrong device size refused" run FLASH flash; [[ ! -s $t/writes ]] || { echo FAIL; fail=1; }
expect "RESTORED" "restore-backup" run RESTORE restore-backup
cmp -s "$t/orig" "$t/d.img" && echo "ok   restore is bit-identical" || { echo "FAIL restore"; fail=1; }
stub $S 'echo Resetting...'; rm -f "$t"/b/*; : > "$t/writes"
expect "not confirmed" "install needs ERASE" run no install
cmp -s "$t/orig" "$t/d.img" && [[ ! -s $t/writes ]] && echo "ok   refused install wrote nothing" || { echo FAIL; fail=1; }
expect "FLASHED" "install without backup" run $'ERASE\n\nFLASH' install; [[ $(wc -l < "$t/writes") == 1 ]] || { echo "FAIL count"; fail=1; }
expect "skipping the erase" "install can be resumed" run $'\nFLASH' install
expect "no verified backup" "separate format still needs a backup" run ERASE format
dd if=/dev/urandom of="$t/d.img" bs=4096 count=70 conv=notrunc status=none; export NOBACKUP=1; cp "$t/d.img" "$t/junk"; expect "not one this script knows" "unknown layout refused" run ERASE install; cmp -s "$t/junk" "$t/d.img" || { echo "FAIL junk written"; fail=1; }
[[ $fail == 0 ]] && echo ALL PASSED || { echo SOME FAILED; exit 1; }
