#!/usr/bin/env bash
# runs inside the container started by build.sh
set -euo pipefail; cd /w/apps; N=.work/NanoApps; SDK=$PWD/$N/sdk; O=.work/out; mkdir -p $O
git config --global --add safe.directory '*'
A="-mthumb -mcpu=cortex-a5 -mfloat-abi=soft -mword-relocations"
python3 shared/make_font.py "$(find /usr/share/fonts -name 'NotoSans\[*wght\].ttf' | head -1)" $O/font.h
python3 themes/make_previews.py $O/art.h
link() { local n=$1; shift; arm-none-eabi-gcc $A -nostdlib -Wl,--gc-sections,--build-id=none,-q,-e,payload_entry,-Ttext,0,--no-warn-rwx-segments -o $O/$n.elf "$@" -lc -lgcc; python3 $N/tools/mkrelocapp.py $O/$n.elf $O/$n.hbapp payload_entry; }
small() { # name, sources..., -- , SDK parts...
  local n=$1 d=$O/$1.o objs=() f; shift; mkdir -p $d
  for f in "$@"; do local o=$d/$(basename "$f" .c).o w=-w; [[ $f == .work/* ]] || w="-Wall -Wextra"
    arm-none-eabi-gcc $A -fno-pic -fno-common -ffreestanding -ffunction-sections -fdata-sections -O2 -std=gnu11 -DHB_LV_RELOC $w -I$SDK -I$N/extensions/coverflow/src -I$O -Ishared -c "$f" -o $o; objs+=($o); done
  link $n "${objs[@]}"; }
S=$N/sdk; base="$S/hb_raw_surface.c $S/hb_surface_input.c $S/hb_touch_mb.c $S/hb_fs.c $S/hb_heap.c $S/hb_shared.c $S/hb_time.c $S/hb_trace.c $S/hb_sysfx.c $S/hb_rtc.c"
small myvideos my-videos/videos.c my-videos/player.c $base $S/hb_silver_app.c
small themes themes/themes.c themes/defer.c $base $S/hb_prefs.c
# Doom: its own small C library, a private stack, and a wrapper around the SDK's entry point
D=$O/doom.o; mkdir -p $D; sed -e 's/\bpayload_entry\b/raw_entry/' -e 's/section(".text.entry"), //' $S/hb_raw_surface.c > $D/raw_surface.c
F="$A -fno-pic -fno-common -fno-builtin -ffunction-sections -fdata-sections -fno-strict-aliasing -fwrapv -fno-exceptions -O2 -std=gnu11 -DNORMALUNIX -DLINUX -D_DEFAULT_SOURCE -DHB_LV_RELOC -w -Idoom/engine -Idoom/src -I$SDK"
for f in doom/engine/*.c doom/src/*.c $D/raw_surface.c $S/hb_{surface_input,touch_mb,accel,fs,heap,time,font,trace,shared}.c; do echo "arm-none-eabi-gcc $F -c $f -o $D/$(basename $f .c).o"; done | xargs -P 8 -I{} sh -c '{}'
arm-none-eabi-gcc $A -c doom/src/nano_stack.S -o $D/nano_stack.o; link doom $D/*.o
for a in doom:doom my-videos:myvideos themes:themes; do d=${a%%:*} n=${a##*:}; t=$N/apps/$n; mkdir -p $t/build; cp $d/Info.plist $t/; cp $O/$n.hbapp $t/build/; printf 'all:\n\t@true\n' > $t/Makefile; done
cd $N
[ -f tools/dependencies/fontawesome/metadata/icons.json ] || python3 -c '   # icon font, fetched the way NanoApps does it
import importlib.machinery as m, importlib.util as u, sys
sys.argv=["start"]; l=m.SourceFileLoader("st","start"); x=u.module_from_spec(u.spec_from_loader("st",l)); l.exec_module(x); x.setup_fontawesome()'
python3 -c 'import sys; sys.path.insert(0,"tools"); from package_app import package_app; [package_app(n) for n in ("doom","myvideos","themes")]' | grep Package
cp build/packages/doom.zip /w/prebuilt/Doom.zip; cp build/packages/myvideos.zip /w/prebuilt/My-Videos.zip; cp build/packages/themes.zip /w/prebuilt/Themes.zip; cd /w/prebuilt; sha256sum Doom.zip My-Videos.zip Themes.zip | tee SHA256SUMS
