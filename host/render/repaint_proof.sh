#!/bin/bash
# The repaint, and the instrument that has to be able to say "no".
#
# A gate command is one word to the runner (`for g in $(GATES)` splits on spaces), so this wrapper is
# what the gate line names. It runs the check over the boards, then the selftest that requires a press
# which never reaches the input device to be refused. Both must pass: a check whose control cannot
# fail is a number, not an instrument.
set -u
cd "$(dirname "$0")"
# The frames this probe writes are not the sweep's, and a gate that reads frames must read the ones it
# wrote: leaving drivehash-*.layout in the shared directory made check_ui_copy read a probe frame as a
# screen and report a source identifier on it.
rm -f /tmp/hb-render/drivehash-*.layout /tmp/hb-render/drivehash-*.ppm
QAREEN_ROOT=../.. python3 ../tests/check_repaint.py || exit 1
QAREEN_ROOT=../.. python3 ../tests/check_repaint.py --selftest || exit 1
rm -f /tmp/hb-render/drivehash-*.layout /tmp/hb-render/drivehash-*.ppm
