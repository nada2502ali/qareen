#!/bin/bash
# The repaint, and the instrument that has to be able to say "no".
#
# A gate command is one word to the runner (`for g in $(GATES)` splits on spaces), so this wrapper is
# what the gate line names. It runs the check over the boards, then the selftest that requires a press
# which never reaches the input device to be refused. Both must pass: a check whose control cannot
# fail is a number, not an instrument.
set -u
cd "$(dirname "$0")"
# Item 46: the probe writes into $HB_OUT_DIR/repaint, a directory it creates and names itself, and the two cleanup
# lines that used to sit here are gone. They named /tmp/hb-render while the probe wrote into the directory the runner
# handed it, so under the runner they deleted nothing and left the probe's drivehash frames where check_ui_copy reads
# screens - a cleanup that succeeds on nothing and a wrong reading that looks clean. A delete is not needed for a
# directory the probe owns, and a delete nobody can see working is not evidence that anything was cleaned.
if [ -z "${HB_OUT_DIR:-}" ]; then
  echo "NOT RUN: HB_OUT_DIR is not set - this probe writes its frames where the run points it, and a directory named here would be another run's"
  exit 2
fi
QAREEN_ROOT=../.. python3 ../tests/check_repaint.py || exit 1
QAREEN_ROOT=../.. python3 ../tests/check_repaint.py --selftest || exit 1
