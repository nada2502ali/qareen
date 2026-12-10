#!/bin/bash
# The repaint, and the instrument that has to be able to say "no".
#
# A gate command is one word to the runner (`for g in $(GATES)` splits on spaces), so this wrapper is
# what the gate line names. It runs the check over the boards, then the selftest that requires a press
# which never reaches the input device to be refused. Both must pass: a check whose control cannot
# fail is a number, not an instrument.
set -u
cd "$(dirname "$0")"
QAREEN_ROOT=../.. python3 ../tests/check_repaint.py || exit 1
QAREEN_ROOT=../.. python3 ../tests/check_repaint.py --selftest || exit 1
