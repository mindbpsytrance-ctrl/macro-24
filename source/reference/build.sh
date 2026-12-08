#!/bin/sh
# Builds plaits_render from the upstream Plaits sources (upstream/eurorack, stmlib linked in).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
ER="$HERE/../upstream/eurorack"
SRC=$(find "$ER/plaits/dsp" "$ER/plaits/resources.cc" \
      "$ER/stmlib/dsp/units.cc" "$ER/stmlib/utils/random.cc" -name '*.cc')
mkdir -p "$HERE/build"
g++ -O2 -std=c++14 -DTEST -msse2 -w -include cstdio -I"$ER" "$HERE/plaits_render.cc" $SRC -o "$HERE/build/plaits_render" -lm
echo "built $HERE/build/plaits_render"
