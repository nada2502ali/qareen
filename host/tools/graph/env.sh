#!/bin/bash
# Shared dependency check for the Joern tools in this directory. Sourced, never run directly.
# Versions proven on 2026-12-07: joern 4.0.703, Temurin JDK 17.0.21.1+2, graphify 0.9.110 (optional).
# Nothing here assumes a particular install prefix; set the variables or leave the defaults unset and it stops.
die() { echo "MISSING: $*" >&2; echo "install recipe: README.md in $(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)" >&2; exit 2; }

[ -n "${JAVA_HOME:-}" ] || die "JAVA_HOME is not set. joern 4.0.703 is compiled for class file 61 and a JDK 11 refuses it (UnsupportedClassVersionError, up to 55.0)"
[ -x "$JAVA_HOME/bin/java" ] || die "no executable at \$JAVA_HOME/bin/java (JAVA_HOME=$JAVA_HOME)"
JVER=$("$JAVA_HOME/bin/java" -version 2>&1 | head -1)
case "$JVER" in
  *'"1.'[1-6]'.'*) die "JAVA_HOME=$JAVA_HOME is $JVER; need 17 or newer" ;;
esac
export PATH="$JAVA_HOME/bin:$PATH"

JOERN=${JOERN:-${JOERN_HOME:-}}
[ -n "$JOERN" ] || die "JOERN is not set (path to the joern-cli directory, the one holding joern-parse and joern)"
[ -x "$JOERN/joern-parse" ] || die "no joern-parse in JOERN=$JOERN"
[ -x "$JOERN/joern" ] || die "no joern in JOERN=$JOERN"

if [ -n "${GV:-}" ]; then
  [ -x "$GV" ] || die "GV=$GV is set but not executable"
else
  GV=""
fi
