#!/bin/bash
# Layer check: the kernel must not use the UI, and the UI must not touch hardware.
#   kernel/ drivers/ platform/ -> may not include any UI / graphics / asset header
#   ui/ gfx/ framework/        -> may not include io.h (ports / MMIO), usb.h or anything from platform/
#   apps/                      -> may only use the app API: appfw.h, kit.h, gfx.h, text.h, rtc.h, timer.h (no ui.h, no hardware, no home screen internals)
# Run:  tools/check_layers.sh   (also runs at the start of tests/run.sh)
cd "$(dirname "$0")/.."
bad=0
chk(){ # dirs, forbidden regex, message
  out=$(grep -n -E "#include +\"($2)\"" $1 2>/dev/null)
  if [ -n "$out" ]; then echo "LAYER VIOLATION: $3"; echo "$out"; bad=1; fi
}
chk "$(ls kernel/*.c kernel/*.S drivers/*.c platform/*/*.c 2>/dev/null)" "ui\.h|gfx\.h|text\.h|tex\.h|blur\.h|anim\.h|assets\.h" "kernel side includes a UI header"
chk "$(ls ui/*.c ui/kit/*.c gfx/*.c framework/*.c 2>/dev/null)" "io\.h|usb\.h|platform\.h" "UI side includes a hardware header (use hal.h: screen, pointer, timer)"
chk "$(ls apps/*/*.c apps/*/*/*.c 2>/dev/null)" "ui\.h|io\.h|usb\.h|platform\.h|hal\.h|pointer\.h|heap\.h|config\.h|assets\.h|tex\.h|blur\.h|anim\.h" "an app includes something that is not app API (apps may use appfw.h, kit.h, gfx.h, text.h, rtc.h, timer.h)"
[ $bad = 0 ] && echo "layers OK (kernel does not use ui, ui does not touch hardware)"
exit $bad
