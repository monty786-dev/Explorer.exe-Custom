#!/bin/sh
# Puts Wine's original explorer.exe back everywhere. Run it from a Linux shell INSIDE Winlator's system
# (a terminal in the container, or any shell that can see Winlator's imagefs). Safe to run twice.
# It handles the new tool  (explorer.exe.orig)  and the older redirect tools  (explorer_orig/explorer.exe).
ROOT="${1:-/}"
echo "Searching $ROOT ..."
find "$ROOT" -xdev -type f -name 'explorer.exe.orig' 2>/dev/null | while read -r F; do
  D=$(dirname "$F")
  mv -f "$D/explorer.exe" "$D/explorer.exe.new" 2>/dev/null
  mv -f "$F" "$D/explorer.exe" && rm -f "$D/explorer.exe.new" "$D/explorer.exe.prev" && echo "restored: $D/explorer.exe"
done
find "$ROOT" -xdev -type d -name explorer_orig 2>/dev/null | while read -r O; do
  P=$(dirname "$O")
  if [ -f "$O/explorer.exe" ]; then
    cp -f "$O/explorer.exe" "$P/explorer.exe" && rm -rf "$O" "$P/explorer_redirect.ini" "$P/explorer_stub_old.tmp" && echo "restored (old tool): $P/explorer.exe"
  fi
done
echo "Done. Start the container again."
