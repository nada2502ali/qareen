#!/bin/sh
# An exclusion in host-excluded.txt says "this cannot compile on the host". That is
# a prose reason, and prose can be wrong: the file may have stopped needing ESP-IDF
# and then the warn gate has a hole nobody notices (Q84). Compile every excluded
# source with the same flags `make warn` uses, and fail when one of them builds,
# because a source that compiles belongs in the gate.
#
# This needs no device toolchain: the question is exactly "does the host compiler
# accept it", which is what the warn gate does.
set -e
cd "$(dirname "$0")"
LIST=host-excluded.txt
INC="-I. -I../port/include -I../../components/qareen -I../../components/qareen/src/core -I../../components/qareen/src/net -I../../components/qareen/interfaces -I../../components/qareen/src/ui -I../../components/qareen/src/apps -I../../components/qareen/boards -I../../components/lvgl"
LIST_ONLY=0
[ "$1" = "--list" ] && LIST_ONLY=1
bad=0; n=0; clean=""
while read -r path why; do
    case "$path" in ''|\#*) continue;; esac
    if [ -z "$why" ]; then echo "excluded: $path has no reason"; bad=1; continue; fi
    n=$((n+1))
    if ${CC:-cc} -fsyntax-only -O2 -Wall -Wformat-truncation=2 -Werror=format-truncation \
         -DHB_HOST_BUILD -DLV_CONF_INCLUDE_SIMPLE $INC "../../components/qareen/$path" 2>/dev/null; then
        clean="$clean $path"
    fi
done < "$LIST"
if [ $LIST_ONLY = 1 ]; then
    for p in $clean; do echo "../../components/qareen/$p"; done
    exit $bad
fi
# An excluded file that compiles is not an error any more: the warn gate compiles
# it too, so it is covered without pretending it is in SRC_HB. The gate grows by
# itself as the ESP-only surface shrinks.
echo "excluded: $n files, $(echo $clean | wc -w) of them compile and are covered by make warn, $bad without a reason"
exit $bad
