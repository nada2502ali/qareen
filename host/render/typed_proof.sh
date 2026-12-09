#!/bin/sh
# N9: a key must reach the keypad indev however long the HAL poll takes. The two indevs are separate timers and
# share one poll; the cache used to be keyed on the millisecond tick, so a poll that took a millisecond (an I2C
# read) sent the second reader to an empty second poll and the typed word never arrived. This types a word on
# the T-Deck profile with the poll costing 0, 1 and 2 ms and reads the field. Pre-fix, cost 1 and 2 read an
# empty field (recorded in the commit that fixed it). Proxy: a simulated poll cost on a host, no board.
#
# The Cardputer is here because it is the other kind of keyboard: its profile declares a matrix scan and the
# T-Deck's declares an I2C keyboard MCU, and they reach the field through different code. A gate that only ran
# the T-Deck would call the keyboard path proved while the matrix board's profile could have selected no keypad
# indev at all. The kind is read as well as the word: a board that quietly fell back to the encoder would still
# print an empty field, but the two facts fail separately so the line says which one broke.
set -u
fail=0
n=0
for board in t-deck cardputer; do
    for cost in 0 1 2; do
        out=$(HB_POLL_COST_MS=$cost HB_BOARD=$board HB_TYPE=hello ./render typed terminal 2>&1)
        kind=$(printf '%s\n' "$out" | sed -n 's/^typed|indev=//p')
        got=$(printf '%s\n' "$out" | sed -n 's/^typed|field=//p')
        n=$((n+1))
        [ "$kind" = keypad ] || { echo "typed: $board at ${cost} ms - the indev is '$kind', not keypad"; fail=1; }
        [ "$got" = hello ] || { echo "typed: $board at ${cost} ms - the field holds '$got', not 'hello'"; fail=1; }
    done
done
[ "$fail" = 0 ] && echo "typed: $n of $n board/poll-cost pairs type the word through a keypad indev"
exit $fail
