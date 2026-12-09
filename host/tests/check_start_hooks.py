#!/usr/bin/env python3
"""An app's start hook does not swallow a failure it could report.

Q364 closed: the framework honours the hook's result now (hb_app.c refuses, names the sentence and does not set RUNNING), so
the remaining question is per hook: can this hook tell the framework that its work failed? A hook that calls something
that can fail and then returns HB_OK whatever came back cannot, and the app reads as running on a device where it never
started.

The rule is the one the row is about, not a shape: a hook that returns a literal HB_OK while its body calls another
function is the defect. A hook that returns the call's result can report a failure, and a hook whose body calls nothing
(a flag, a redraw) has no failure to report and is left alone - that is the difference between "returns a constant" and
"cannot report a failure", and this check can only see the first of the two. It says so here rather than implying it
covers the second: a hook that calls a function whose result it checks in a branch, and then returns HB_OK anyway on
that branch, is a shape this reads as honest.

  python3 check_start_hooks.py              the check
  python3 check_start_hooks.py --selftest   proves it red on a swallowing hook, and clean on the two honest shapes
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2])
APPS = ROOT / "components/qareen/src/apps"
ASSIGN = re.compile(r"\.start\s*=\s*([a-z_][\w]*)")
# A definition line, with the body on the same line or opening on the next: both shapes are in this tree, and the
# one-line hook is exactly the shape the row is about.
DEF = re.compile(r"^[a-z_][\w \t\*]*\b([a-z_][\w]*)\s*\([^;{]*\)\s*(\{|$)")
CALL = re.compile(r"\b([a-z_][\w]*)\s*\(")
NOT_A_CALL = {"if", "while", "for", "switch", "return", "sizeof", "snprintf", "memset", "strcmp", "strncmp"}


def body_of(lines, name):
    """The body of function `name`, or None."""
    for i, line in enumerate(lines):
        m = DEF.match(line.rstrip())
        if m and m.group(1) == name:
            j = i
            while j < len(lines) and "{" not in lines[j]:
                j += 1
            depth = 0
            for k in range(j, len(lines)):
                depth += lines[k].count("{") - lines[k].count("}")
                if depth == 0 and k > j:
                    return "\n".join(lines[i:k + 1])
            return "\n".join(lines[i:])
    return None


def judge(text, label):
    """(ok, message) for one app source."""
    lines = text.splitlines()
    problems = []
    hooks = [m.group(1) for m in ASSIGN.finditer(text)]
    for name in hooks:
        body = body_of(lines, name)
        if body is None:
            problems.append("%s: .start = %s but no such function is defined here" % (label, name))
            continue
        returns_ok = re.search(r"return\s+HB_OK\s*;", body) is not None
        if not returns_ok:
            continue                      # it returns a value, so it can report a failure
        calls = [c for c in CALL.findall(body) if c not in NOT_A_CALL and c != name]
        if calls:
            problems.append("%s: %s() returns HB_OK after calling %s() - the framework cannot hear that it failed"
                            % (label, name, calls[0]))
    return (not problems), problems, len(hooks)


def main(argv):
    if "--selftest" in argv:
        swallowing = ('static hb_result_t start(void)\n{\n    start_radio();\n    return HB_OK;\n}\n'
                      'static const app_t a = { .start = start };\n')
        propagating = ('static hb_result_t start(void)\n{\n    return start_radio();\n}\n'
                       'static const app_t a = { .start = start };\n')
        flag_only = ('static hb_result_t start(void)\n{\n    s_dirty = true;\n    return HB_OK;\n}\n'
                     'static const app_t a = { .start = start };\n')
        cases = [("a hook that swallows the result", swallowing, False),
                 ("a hook that returns it", propagating, True),
                 ("a hook with no work to fail", flag_only, True)]
        disagreed = 0
        for name, text, want in cases:
            ok, problems, _n = judge(text, name)
            print("  %-40s %s" % (name, "clean" if ok else "red"))
            if ok != want:
                disagreed += 1
                for p in problems:
                    print("    " + p)
        print("check_start_hooks selftest: %d cases, %d disagreed" % (len(cases), disagreed))
        return 1 if disagreed else 0

    scanned, hooks, bad = 0, 0, []
    for path in sorted(APPS.glob("*.c")):
        scanned += 1
        ok, problems, n = judge(path.read_text(encoding="utf-8", errors="replace"), path.name)
        hooks += n
        bad += problems
    if scanned == 0:
        print("check_start_hooks: no app source under %s - nothing was measured" % APPS)
        return 1
    if hooks == 0:
        print("check_start_hooks: %d app source(s) and no start hook registered - the shape moved and this check is "
              "blind" % scanned)
        return 1
    for b in bad:
        print("check_start_hooks: FAIL " + b)
    if bad:
        return 1
    print("check_start_hooks: %d start hook(s) over %d app source(s), none of them swallows a failure it could report"
          % (hooks, scanned))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
