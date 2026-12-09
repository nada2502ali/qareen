#!/usr/bin/env python3
"""Q396 closed: the boot self-test prints no duration it did not measure.

The row was five green OKs with invented millisecond figures - 8 for the panel, 2 for PSRAM, 31 for the FAT volume,
64 for the radio - on the first screen an operator sees, in a product whose claim is that its records are true. A
plausible number is worse than none because it survives review.

Three facts hold that, and each is checked here because each can be undone by one line:
  1. probe_step() never writes a non-zero literal into *ms - the only way a duration reaches the screen is a
     measurement, and there is no measurement off a device;
  2. the status line prints a duration only when ms > 0, and the number it prints is the one the probe returned;
  3. a step that could not be probed prints "--", and the count of unmeasured steps comes from the probe loop rather
     than from a literal.

Exit 0 when all three hold, 1 otherwise. A run that cannot find probe_step() fails: nothing measured is not a pass.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
SRC = os.path.join(ROOT, "components/qareen/src/ui/screen_boot.c")


def main():
    if not os.path.exists(SRC):
        print("check_boot_steps: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    text = open(SRC, encoding="utf-8", errors="replace").read()
    if "probe_step(" not in text:
        print("check_boot_steps: screen_boot.c has no probe_step() - nothing was measured")
        return 1
    problems = []
    # Comments are prose about the rule, not the rule: the Q451 closed note quotes the format string it warns about.
    code_text = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), text, flags=re.S)

    # 1. No invented duration.
    for n, ln in enumerate(code_text.splitlines(), 1):
        code = ln.split("//")[0]
        m = re.search(r"\*\s*ms\s*=\s*([1-9][0-9]*)\s*;", code)
        if m:
            problems.append("screen_boot.c:%d writes a literal %s into *ms - a duration nothing measured"
                            % (n, m.group(1)))

    # 2. A duration is printed only for a measured step, and it is the probe's number.
    if "st == STEP_OK && ms > 0" not in text:
        problems.append("the status line does not require ms > 0 before printing a duration")
    for n, ln in enumerate(code_text.splitlines(), 1):
        code = ln.split("//")[0]
        if '"OK  %u ms"' in code and "(unsigned)ms" not in code:
            problems.append("screen_boot.c:%d prints a duration that is not the probe's ms" % n)

    # 3. An unprobed step says so, and the count comes from the loop.
    if 'snprintf(status, sizeof(status), "--")' not in text:
        problems.append('a step that could not be probed does not print "--"')
    if "if (st == STEP_SKIP) unmeasured++;" not in text:
        problems.append("the unmeasured count is not taken from the probe loop")

    if problems:
        print("check_boot_steps: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_boot_steps: no duration is printed that a probe did not return, an unprobed step prints \"--\", "
          "and the unmeasured count is taken from the loop")
    return 0


if __name__ == "__main__":
    sys.exit(main())
