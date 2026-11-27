#!/bin/sh
# Re-runs the checks I did: (1) every new file compiles cleanly against a header shim, (2) the real new code
# is run against a simulated Windows (windows, messages, GDI, registry) under AddressSanitizer,
# (3) screenshots are rendered from the recorded drawing calls.   Needs gcc and python3 with Pillow.
set -e
cd "$(dirname "$0")"
SRC=../overlay/programs/explorer
for f in shellui taskbar startpanel settingswnd; do
  echo "== syntax check $f.c"
  gcc -fsyntax-only -std=gnu11 -fshort-wchar -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare \
      -Wno-missing-field-initializers -Ishim -I$SRC $SRC/$f.c
done
echo "== simulated session (AddressSanitizer)"
gcc -g -O0 -fshort-wchar -std=gnu11 -w -fsanitize=address -fno-omit-frame-pointer -Ishim -I$SRC \
    drive.c $SRC/shellui.c $SRC/taskbar.c $SRC/startpanel.c $SRC/settingswnd.c -o drive
rm -f snap_*.txt
./drive
echo "== rendering screenshots"
python3 render2.py snap_*.txt
