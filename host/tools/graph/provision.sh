#!/bin/bash
# Provision the graph toolchain into a prefix, then optionally build the feature map.
# usage: provision.sh <prefix> [<tarball-or-tree> [workdir]]
#   installs: joern 4.0.703, Temurin JDK 17, graphify 0.9.110 (all under <prefix>, no root)
#   then, if a tree is given: build_feature_map.sh <tree> <workdir>
# Idempotent: anything already correct in <prefix> is skipped, including a verified archive, so a rerun after
# a sandbox restart costs nothing if the prefix survived. Network is needed only for what is missing.
# Nothing is written outside <prefix> (pip runs with no cache dir).
set -euo pipefail
PREFIX=${1:?usage: provision.sh <prefix> [<tarball-or-tree> [workdir]]}
TB=${2:-}
W=${3:-}
HERE=$(cd "$(dirname "$0")" && pwd)
DL=$PREFIX/dl
mkdir -p "$DL"
fail() { echo "FAILED: $*" >&2; exit 1; }
need() { command -v "$1" >/dev/null 2>&1 || fail "$1 is not installed on this machine (needed to $2)"; }
need curl "download the toolchain"
need unzip "unpack joern"
need tar "unpack the jdk"
need python3 "create the graphify venv"
case "$(uname -m)" in
  x86_64)  JARCH=x64;      JASSET=joern-cli-linux-x86_64.zip ;;
  aarch64|arm64) JARCH=aarch64; JASSET=joern-cli-linux-arm64.zip ;;
  *) fail "unsupported architecture $(uname -m)" ;;
esac
JVER=v4.0.703

# 1. JDK 17. joern 4.0.703 is class file 61 and a JDK 11 refuses it.
JDK=$PREFIX/jdk
if [ -x "$JDK/bin/java" ] && "$JDK/bin/java" -version 2>&1 | head -1 | grep -qE '"(1[7-9]|2[0-9])\.'; then
  echo "jdk: present at $JDK (skipped)"
else
  T=$DL/jdk.tgz
  if [ ! -s "$T" ]; then
    echo "jdk: downloading Temurin 17"
    curl -fSL --retry 3 -o "$T" "https://api.adoptium.net/v3/binary/latest/17/ga/linux/$JARCH/jdk/hotspot/normal/eclipse" \
      || fail "jdk download from api.adoptium.net (network)"
  fi
  rm -rf "$JDK"; mkdir -p "$JDK"
  tar xzf "$T" -C "$JDK" --strip-components=1 || fail "jdk extract ($T)"
  [ -x "$JDK/bin/java" ] || fail "jdk extract produced no bin/java"
  echo "jdk: installed $("$JDK/bin/java" -version 2>&1 | head -1)"
fi

# 2. joern. 1.8 GB; the verified archive is kept in the prefix so a rerun never downloads it again.
JOERN=$PREFIX/joern/joern-cli
if [ -x "$JOERN/joern-parse" ] && [ -x "$JOERN/joern" ]; then
  echo "joern: present at $JOERN (skipped)"
else
  Z=$DL/$JASSET
  URL="https://github.com/joernio/joern/releases/download/$JVER/$JASSET"
  WANT=$(curl -fsSL "$URL.sha512" 2>/dev/null | awk '{print $1}')
  [ -n "${WANT:-}" ] || fail "joern sha512 fetch from $URL.sha512 (network)"
  verified() { [ -s "$Z" ] && [ "$(sha512sum "$Z" | awk '{print $1}')" = "$WANT" ]; }
  if verified; then
    echo "joern: archive already downloaded and verified (skipped)"
  else
    for i in 1 2 3 4 5 6; do
      curl -fSL -C - --retry 2 --max-time 110 -o "$Z" "$URL" || true
      verified && break
      echo "joern: still incomplete after attempt $i, resuming"
    done
    verified || fail "joern download ($JASSET, 1.8 GB) did not complete; rerun provision.sh to resume from $Z"
  fi
  mkdir -p "$PREFIX/joern"
  unzip -q -o "$Z" -d "$PREFIX/joern" || fail "joern unzip ($Z)"
  [ -x "$JOERN/joern-parse" ] || fail "joern unzip produced no joern-parse at $JOERN"
  echo "joern: installed $JVER at $JOERN"
fi

# 3. graphify, pinned: 0.9.110 is what pip resolves on python 3.10, and a newer release changes the graph.
GVBIN=$PREFIX/gv/bin/graphify
if [ -x "$GVBIN" ] && "$GVBIN" --version 2>/dev/null | grep -q '0\.9\.110'; then
  echo "graphify: present at $GVBIN (skipped)"
else
  [ -d "$PREFIX/gv" ] || python3 -m venv "$PREFIX/gv" || fail "python venv at $PREFIX/gv"
  PIP_NO_CACHE_DIR=1 "$PREFIX/gv/bin/pip" -q install 'graphifyy==0.9.110' || fail "graphify pip install (network, PyPI graphifyy==0.9.110)"
  "$GVBIN" --version 2>/dev/null | grep -q '0\.9\.110' || fail "graphify installed but reports: $("$GVBIN" --version 2>&1 | head -1)"
  echo "graphify: installed 0.9.110 at $GVBIN"
fi

export JAVA_HOME=$JDK JOERN=$JOERN GV=$GVBIN
echo "provisioned: JAVA_HOME=$JAVA_HOME JOERN=$JOERN GV=$GV"
if [ -n "$TB" ]; then
  [ -d "$TB" ] || [ -f "$TB" ] || fail "no such tree: $TB"
  bash "$HERE/build_feature_map.sh" "$TB" "${W:-$PREFIX/build}"
else
  echo "no tree given; toolchain only"
fi
