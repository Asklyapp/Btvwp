#!/bin/bash
# Render regression test.  tests/run.sh           compare with the stored checksums
#                          tests/run.sh --update  store new checksums (after an intended visual change)
set -e
cd "$(dirname "$0")/.."
B=build/test; mkdir -p $B
M="kernel/heap.c kernel/timer.c kernel/rtc.c kernel/util.c drivers/framebuffer.c drivers/mouse.c gfx/layer.c gfx/draw.c gfx/text.c gfx/tex.c gfx/blur.c ui/anim.c ui/boot_screen.c ui/wallpaper.c ui/lock_screen.c ui/status_bar.c ui/phone.c ui/home_screen.c ui/app_window.c ui/cursor.c ui/debug_overlay.c assets/font.c assets/icons.c assets/inflate.c"
gcc -m64 -O2 -w -fno-math-errno -Dmemset=k_memset -Dmemcpy=k_memcpy -Itests/host_inc -Itests -Iinclude -o $B/render_test tests/render_test.c $M -lm
rc=0
for res in "1024 768" "1280 720" "800 600" "720 1480" "360 740" "288 608"; do
  g=tests/golden_${res// /x}.txt
  $B/render_test $res > $B/out.txt
  if [ "$1" = "--update" ]; then cp $B/out.txt $g; echo "[$res] stored"; continue; fi
  if cmp -s $B/out.txt $g; then echo "[$res] OK"; else echo "[$res] CHANGED"; diff $g $B/out.txt | head -6; rc=1; fi
done
exit $rc
