#!/bin/bash
# Starts each named level in slot $1 and pictures it at 30 and 35 s, as analysis/lv-<level>.png/.log. usage: sweep.sh <slot> <level>...
cd "$(dirname "$0")/.." || exit 1
S=$1; shift
for l in "$@"; do NOBUILD=1 SC_NO_MOVIES=1 LINES_OUT=1 SLOT=$S bash tools/test.sh "lv-$l" 30,35 "$l" tools/scripts/any.txt > /dev/null 2>&1
  echo "$l: $(grep -c 'frame captured' "analysis/lv-$l.log") pictures, $(grep -ciE 'crash|exception|assert|missing kernel|unimplemented' "analysis/lv-$l.log") suspicious lines"; done
