#!/bin/sh
# The log-reserve suite: the auditor's probe, extended with section F.
#
# Sections A-E are the auditor's, written to be run against a tree whose log path is derived from the
# storage root (Q277 closed). Section F is mine (Q272 closed): it raises the free space above the floor and shows the log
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
# Q604: the probe binary now carries its own verdict in its exit code, and under `set -e` a non-zero exit here
# killed the script before it printed a single line - the failure would have been invisible. Capture the status,
# print what the probe said, then refuse.
set +e
out=$("$P/probe"); prc=$?
set -e
printf '%s\n' "$out"
if [ "$prc" -ne 0 ]; then
  echo "logreserve: FAIL - the probe's own checks failed; the FAIL lines above say which"
  exit 1
fi
# Q273: an unmeasurable volume must stop the log. The measurement runs every 32 lines, so the honest bound is
# "far below the 100 it wrote when it failed open", not zero.
b_lines=$(printf '%s\n' "$out" | sed -n 's/.*unmeasurable volume, 100 writes: \([0-9][0-9]*\) lines.*/\1/p')
if [ -z "$b_lines" ]; then
  echo "logreserve: FAIL - section B did not run"; exit 1
elif [ "$b_lines" -gt 31 ]; then
  # Q288: the bound is the measurement interval, not the 100 the tree wrote when it failed open. At most 31
  # lines can reach the card before the first check ((s_seq & 31u) == 0), so anything above 31 is a block that
  # did not take effect on the first check - which is the defect, not a near miss.
  echo "logreserve: FAIL - an unmeasurable volume still writes to the card (Q273): $b_lines lines, bound is 31"; exit 1
else
  echo "logreserve: an unmeasurable volume stops the log after $b_lines lines (Q273)"
fi
# Q276: CLEAR clears the card's file as well as the ring, and the page's status line reports what the card holds.
# The assertion is on the file after the clear, and on the counters agreeing with it: a page that reports a size
# nothing measured is the surface telling a plausible story (Q275's shape, one layer up).
h_line=$(printf '%s\n' "$out" | grep -c "counted, said once, no, then yes" || true)
if [ "$h_line" -ne 1 ]; then
  echo "logreserve: FAIL - a closed finding: a failed open is not counted, not said, or persisting() still answers 1"
  printf '%s\n' "$out" | sed -n '/=== H\./,/WRONG/p' | head -6
  exit 1
fi
echo "logreserve: a failed open is counted, said once, and persisting() answers no until it recovers (a closed finding)"
d_line=$(printf '%s\n' "$out" | sed -n 's/.*file after clear: \([0-9][0-9]*\) lines; the page says \([0-9][0-9]*\) B, \([0-9][0-9]*\) lines.*/\1 \2 \3/p')
if [ -z "$d_line" ]; then
  echo "logreserve: FAIL - section D did not run"; exit 1
fi
set -- $d_line
if [ "$1" -ne 0 ]; then
  echo "logreserve: FAIL - CLEAR leaves the card's log behind (Q276): $1 lines"; exit 1
elif [ "$2" -ne 0 ] || [ "$3" -ne 0 ]; then
  echo "logreserve: FAIL - the status line reports $2 B and $3 lines after a clear"; exit 1
else
  echo "logreserve: CLEAR empties the card too, and the status line says so (0 B, 0 lines)"
fi

# Q297: a card that refuses the truncate must not be reported as cleared. The page's numbers must still be the
# file's, so the assertion is that the counters are not zero when the file still holds lines.
d2_line=$(printf '%s\n' "$out" | sed -n 's/.*read-only card: file \([0-9][0-9]*\) lines, \([0-9][0-9]*\) bytes; the page says \([0-9][0-9]*\) B, \([0-9][0-9]*\) lines.*/\1 \2 \3 \4/p')
if [ -z "$d2_line" ]; then
  echo "logreserve: FAIL - section D2 did not run"; exit 1
fi
set -- $d2_line
if [ "$1" -gt 0 ] && { [ "$3" -eq 0 ] || [ "$4" -eq 0 ]; }; then
  echo "logreserve: FAIL - the card refused the clear and the page says cleared (Q297): $1 lines on the card, page says $3 B, $4 lines"; exit 1
elif [ "$1" -ne "$4" ] || [ "$2" -ne "$3" ]; then
  # Q296: the page's numbers are seeded from the file when the handle opens, and "a" is write-only - the byte
  # count seeded and the line count did not. The page and the card have to agree on both.
  echo "logreserve: FAIL - the page disagrees with the card (Q296): card $1 lines / $2 B, page $4 lines / $3 B"
  exit 1
else
  echo "logreserve: a refused clear leaves the page honest, and the page agrees with the card ($1 lines, $2 B)"
fi

# Q304: when the truncate succeeds and the rotated generation cannot be removed, the page must describe the file
# that is now empty, and the ring line must name the file that still holds the lines - the branch where the two
# statements can disagree, made to fire on the host.
d5_line=$(printf '%s\n' "$out" | sed -n 's/.*generation stuck: system.log \([0-9][0-9]*\) bytes, the page says \([0-9][0-9]*\) B, \([0-9][0-9]*\) lines; the ring says: \(.*\)/\1|\2|\3|\4/p')
if [ -z "$d5_line" ]; then
  echo "logreserve: FAIL - section D5 did not run"; exit 1
fi
d5_bytes=$(printf '%s' "$d5_line" | cut -d'|' -f1)
d5_pb=$(printf '%s' "$d5_line" | cut -d'|' -f2)
d5_pl=$(printf '%s' "$d5_line" | cut -d'|' -f3)
d5_msg=$(printf '%s' "$d5_line" | cut -d'|' -f4)
if [ "$d5_bytes" -ne 0 ]; then
  echo "logreserve: FAIL - D5 did not truncate, so it proves nothing ($d5_bytes bytes)"; exit 1
elif [ "$d5_pb" -ne 0 ] || [ "$d5_pl" -ne 0 ]; then
  echo "logreserve: FAIL - the page describes a file that is empty as $d5_pb B, $d5_pl lines (Q304)"; exit 1
elif [ "${d5_msg#*rotated generation}" = "$d5_msg" ]; then
  echo "logreserve: FAIL - the ring does not name the generation that still holds the lines (Q304): $d5_msg"; exit 1
else
  echo "logreserve: a stuck generation leaves an empty file, honest counters, and a ring line that names it"
fi

# Q301: CLEAR leaves neither generation behind. The assertion is on the rotated file, and on the page agreeing with
# what is left: a clear that empties one file and leaves the other at the cap is the number that lies.
d4_line=$(printf '%s\n' "$out" | sed -n 's/.*the previous generation was \([0-9][0-9]*\) bytes; after CLEAR system.log \([-0-9][0-9]*\) bytes, system.log.1 \([-0-9][0-9]*\) bytes.*/\1 \2 \3/p')
if [ -z "$d4_line" ]; then
  echo "logreserve: FAIL - section D4 did not run"; exit 1
fi
set -- $d4_line
if [ "$1" -le 0 ]; then
  echo "logreserve: FAIL - D4 did not rotate, so it proves nothing"; exit 1
elif [ "$2" -gt 0 ] || [ "$3" -gt 0 ]; then
  echo "logreserve: FAIL - CLEAR leaves a generation on the card (Q301): $2 B and $3 B"; exit 1
else
  echo "logreserve: CLEAR leaves neither generation behind (was $1 B, now $2 B and $3 B)"
fi

# Q296: the seed has to read the file. Ten lines on the card, a re-init, one more: the page must say eleven, and
# with fopen "a" it said one - the line half of the pair that looked plausible.
d3_line=$(printf '%s\n' "$out" | sed -n 's/.*after a re-init: card \([0-9][0-9]*\) lines, \([0-9][0-9]*\) bytes; the page says \([0-9][0-9]*\) B, \([0-9][0-9]*\) lines.*/\1 \2 \3 \4/p')
if [ -z "$d3_line" ]; then
  echo "logreserve: FAIL - section D3 did not run"; exit 1
fi
set -- $d3_line
if [ "$1" -ne "$4" ] || [ "$2" -ne "$3" ]; then
  echo "logreserve: FAIL - the page does not count the log it inherited (Q296): card $1 lines / $2 B, page $4 lines / $3 B"; exit 1
else
  echo "logreserve: the page counts the log it inherited ($1 lines, $2 B)"
fi

# Q274 closed: the cap is the promise the file exists to keep, and a rotation that cannot keep the history must not
# cost it. The assertion is on the bytes the probe measured, and on the log still writing: a fix that stops
# writing when the rename fails passes the first half and fails the second, which is the failure this suite is
# about.
e_line=$(printf '%s\n' "$out" | sed -n 's/.*system.log \([0-9][0-9]*\) bytes (cap 262144), \([0-9][0-9]*\) lines, \([0-9][0-9]*\) after one more write.*/\1 \2 \3/p')
if [ -z "$e_line" ]; then
  echo "logreserve: FAIL - section E did not run"; exit 1
fi
set -- $e_line
if [ "$1" -gt 262144 ]; then
  echo "logreserve: FAIL - a failed rotation lets the log grow past its cap (Q274 closed): $1 bytes"; exit 1
elif [ "$2" -le 0 ] || [ "$3" -le "$2" ]; then
  echo "logreserve: FAIL - a failed rotation stops the log instead of rotating it (Q274 closed): $2 lines, $3 after"
  exit 1
else
  echo "logreserve: a failed rotation keeps the cap ($1 bytes) and the log keeps writing ($2 -> $3 lines)"
fi

case "$out" in
  *"WRONG ANSWER"*) echo "logreserve: FAIL - hb_log_persisting() does not answer 1, 0, 1"; exit 1 ;;
  *"answers 1, 0, 1"*) echo "logreserve: persisting() answers 1, 0, 1" ;;
  *) echo "logreserve: FAIL - the three-state check did not run"; exit 1 ;;
esac
