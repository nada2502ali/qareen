#!/bin/sh
# The management token's reveal lasts one visit. The comment in screen_settings.c promised that and the
# code did not keep it: s_token_shown was a file static with one write and no reset, so one tap drew the
# token on every later visit for the life of the process. This gate runs the page the way a person does -
# enter, press Reveal, leave, enter again - and reads the row's own text at each step.
#
# Its second direction is in the gate: the same run with the reset disabled must show the token on the way
# back, or the check is not measuring the reset. A check that passes with its subject removed is a green
# that is the absence of reading.
set -u
fail=0
out=$(HB_FAKE_APS=1 ./render token 2>&1) || {
    echo "token: render token exited non-zero"
    printf '%s\n' "$out" | sed 's/^/  /'
    exit 1
}
printf '%s\n' "$out" | sed 's/^/  /'
entry=$(printf '%s\n' "$out" | sed -n 's/^token|entry=//p')
# The page draws the row's value in the sheet's upper case. This line used to want one spelling, so a page that
# draws REVEAL read as a page with no button at all while the tap it would have taken revealed the token. The
# word the page draws is what is searched for, and the tap line below is what says the tap did anything.
button=$(printf '%s\n' "$out" | sed -n 's/^token|button_upper=//p')
tap=$(printf '%s\n' "$out" | sed -n 's/^token|tap=//p')
back=$(printf '%s\n' "$out" | sed -n 's/^token|back=//p')

[ "$button" = found ] || { echo "token: the row has no Reveal button, so the flow cannot be exercised"; fail=1; }
[ "$entry" = "masked - press Reveal" ] || { echo "token: entry reads '$entry', not the mask"; fail=1; }
[ "$tap" = "0123456789abcdef" ] || { echo "token: the tap reads '$tap', not the token"; fail=1; }
[ "$back" = "masked - press Reveal" ] || { echo "token: leaving and returning reads '$back' - the reveal outlived the visit"; fail=1; }

keep=$(HB_SETTINGS_KEEP_REVEAL=1 HB_FAKE_APS=1 ./render token 2>&1)
keepback=$(printf '%s\n' "$keep" | sed -n 's/^token|back=//p')
if [ "$keepback" != "0123456789abcdef" ]; then
    echo "token: with the reset disabled the return line reads '$keepback' - the check does not measure the reset"
    fail=1
fi

[ $fail -eq 0 ] && echo "token: masked on entry, revealed on the tap, masked again after leaving and returning; with the reset disabled the return line reads the token"
exit $fail
