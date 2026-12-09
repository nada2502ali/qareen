#!/bin/sh
# N9: a key must reach the keypad indev however long the HAL poll takes. The two indevs are separate timers and
# share one poll; the cache used to be keyed on the millisecond tick, so a poll that took a millisecond (an I2C
# read) sent the second reader to an empty second poll and the typed word never arrived. This types a word on
# the T-Deck profile with the poll costing 0, 1 and 2 ms and reads the field. Pre-fix, cost 1 and 2 read an
# empty field (recorded in the commit that fixed it). Proxy: a simulated poll cost on a host, no board.
set -u
fail=0
n=0
for cost in 0 1 2; do
    got=$(HB_POLL_COST_MS=$cost HB_BOARD=t-deck HB_TYPE=hello ./render typed terminal 2>&1 | sed -n 's/^typed|field=//p')
    n=$((n+1))
    [ "$got" = hello ] || { echo "typed: poll cost ${cost} ms - the field holds '$got', not 'hello'"; fail=1; }
done
[ "$fail" = 0 ] && echo "typed: $n of $n poll costs deliver the word"
exit $fail
