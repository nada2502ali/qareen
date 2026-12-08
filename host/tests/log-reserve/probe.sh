#!/bin/sh
# The log-reserve suite: the auditor's probe, extended with section F.
#
# Sections A-E are the auditor's, written to be run against a tree whose log path is derived from the
# storage root (Q277). Section F is mine (Q272): it raises the free space above the floor and shows the log
# restarting, and stops one block short of the hysteresis to show the block holding - a sticky block with no
# proved release turns a full card into a permanently silent log.
#
# Build and run the log-reserve probe against a checked-out Qareen tree.
#   ./qareen-log-reserve-probe.sh /tmp/c_2a2ba90/qareen
# Two worlds, same checks:
#   - the log's path is still the literal /storage/logs/system.log: one line in a /tmp copy is
#     rewritten to point at HB_CARD_ROOT, and the copy is diffed against the tree to prove that
#     is the only change;
#   - the log's path is built from hb_hal_storage_root(): nothing is rewritten, and this file
#     runs against the tree's own source.
set -e
R=${1:?usage: $0 <tree>}
P=/tmp/qprobe57
export HB_CARD_ROOT=${HB_CARD_ROOT:-$P/card}
rm -rf "$P"; mkdir -p "$HB_CARD_ROOT/logs"
SRC="$R/components/qareen/src/core/hb_log.c"
if grep -q '"/storage/logs/system.log"' "$SRC"; then
  echo "mode: literal path - rewriting one line into a /tmp copy"
  sed "s#\"/storage/logs/system.log\"#\"$HB_CARD_ROOT/logs/system.log\"#" "$SRC" > "$P/hb_log_under_test.c"
  sed "s#$HB_CARD_ROOT/logs/system.log#/storage/logs/system.log#" "$P/hb_log_under_test.c" > "$P/hb_log_roundtrip.c"
  if cmp -s "$P/hb_log_roundtrip.c" "$SRC"; then
    echo "copy is identical to the tree except that one path"
  else
    echo "COPY DIFFERS FROM THE TREE - refusing to run"; diff "$P/hb_log_roundtrip.c" "$SRC" | head; exit 1
  fi
else
  echo "mode: tree derives its own path - no source is rewritten"
  cp "$SRC" "$P/hb_log_under_test.c"
  cmp -s "$P/hb_log_under_test.c" "$SRC" && echo "the file under test is byte-identical to the tree"
fi
cp "$(dirname "$0")/probe.c" "$P/probe.c"
cd "$R"
cc -O1 -g -Wall -Wextra -DHB_HOST_BUILD \
  -I host/port/include -I components/qareen -I components/qareen/src/core \
  -I components/qareen/src/net -I components/qareen/interfaces -I components/qareen/boards \
  -o "$P/probe" "$P/probe.c" "$P/hb_log_under_test.c" host/tests/stub_hal.c 2>&1 | grep -v 'implicit declaration of function .rmdir' || true
out=$("$P/probe")
printf '%s\n' "$out"
case "$out" in
  *"WRONG ANSWER"*) echo "logreserve: FAIL - hb_log_persisting() does not answer 1, 0, 1"; exit 1 ;;
  *"answers 1, 0, 1"*) echo "logreserve: persisting() answers 1, 0, 1" ;;
  *) echo "logreserve: FAIL - the three-state check did not run"; exit 1 ;;
esac
