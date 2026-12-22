#!/bin/bash
set -euo pipefail

# E7 Pro must never package the checked-in glibc native libraries.
# Rebuild every JSAPI and helper binary for the device's uClibc-ng ABI first.
npm run build:native:e7pro
npm run build:prod

amr_file=$(find . -maxdepth 1 -type f -name '*.amr' -print -quit)
if [ -z "$amr_file" ]; then
  echo "No AMR package was produced" >&2
  exit 1
fi
base_name="${amr_file##*/}"
base_name="${base_name%.amr}"

adb push "$amr_file" /userdisk/Favorite/
adb shell "miniapp_cli uninstall $base_name" || true
adb shell "miniapp_cli install /userdisk/Favorite/$base_name.amr"
adb shell "miniapp_cli start $base_name"
rm -f "$amr_file"
