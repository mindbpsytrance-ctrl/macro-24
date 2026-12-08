#!/bin/sh
# usage: run.sh OUTDIR file.nitro...  -> Bitwig's Nitro front end; writes OUTDIR/<name>.ll
# BITWIG = your Bitwig Studio install (default /opt/bitwig-studio). Needs javac for the first run.
BITWIG=${BITWIG:-/opt/bitwig-studio}
OUT=$1; shift
mkdir -p "$OUT"
cd "$(dirname "$0")" || exit 1
[ -f NitroLL.class ] || javac -cp "$BITWIG/bin/bitwig.jar:$BITWIG/bin/libs.jar" NitroLL.java || exit 1
"$BITWIG/lib/jre/bin/java" -Dtextsrc=EwK -DinstallationRoot="$BITWIG" \
  -Dnitro.llvm.output="$OUT" -Dsr=${SR:-48000} -Dchunk=${CHUNK:-32} -Dblock=${BLOCK:-32} -cp ".:$BITWIG/bin/bitwig.jar:$BITWIG/bin/libs.jar" NitroLL "$@" 2>&1 \
  | grep -v "^\s*at \|nitro warning"
