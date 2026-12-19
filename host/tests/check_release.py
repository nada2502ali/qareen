#!/usr/bin/env python3
"""A lease has one releaser, and it is the worker that holds it.

The sentence this replaces: "the worker is the only releaser", which was true of app_wifi by
reading and proved by nothing. The rule is a property of call sites, not of what a thread does, so
it can be checked without linking LVGL: in every app that starts a task, the lease is returned at
one site, and that site is inside the function the task runs.

Two call names return a lease, and this check counted one of them until 19 Dec. `hb_hal_radio_release()`
takes the lease; `hb_hal_radio_give_back()` takes the lease and answers what the arbiter said, leaving the
caller's held flag true when it refused. An app that returns its radio through give_back - which is the
form the 18 Dec audit asked for, because a release whose answer was discarded is how an app went on
believing it had let go - was reported as releasing in 0 places, and a red that says "leaks a radio" about
a file that returns it is worse than no check: app_wifi was red for a day with its release on line 232.

Where a file starts a task and returns the lease in more than one place, the check names every site,
because the list of names is the thing to narrow until it is one. Apps that never start a task are out of
scope: they hold no worker to be the releaser.

Usage: check_release.py [--selftest]
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
APPS = ROOT / "components/qareen/src/apps"

# The two ways an app gives a radio back. Kept as one tuple so a third way cannot be added to the tree
# and left out of the count by a check that names one of them.
RETURNS = (r"hb_hal_radio_release\s*\(", r"hb_hal_radio_give_back\s*\(")


def fn_spans(text):
    """(name, start, end) for each top-level function body, by brace counting from its opening {."""
    spans = []
    for m in re.finditer(r"^[A-Za-z_][\w \*]*?\b(\w+)\s*\([^;]*?\)\s*\{", text, re.M):
        i = text.index("{", m.end() - 1)
        depth = 0
        for j in range(i, len(text)):
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
                if depth == 0:
                    spans.append((m.group(1), i, j))
                    break
    return spans


def sites_in(text):
    """Every place this file returns a lease: (function name, line)."""
    spans = fn_spans(text)
    sites = []
    for pat in RETURNS:
        for m in re.finditer(pat, text):
            for name, a, b in spans:
                if a <= m.start() <= b:
                    sites.append((name, text[:m.start()].count("\n") + 1))
                    break
    return sorted(sites, key=lambda s: s[1])


def worker_of(text):
    """The function the file's task runs, or None when the file starts no task."""
    m = re.search(r"hb_task_start\s*\(\s*&\s*\w+\s*,\s*\"[^\"]*\"\s*,\s*(\w+)", text)
    return m.group(1) if m else None


def verdict(text):
    """The complaints about one file's text. Empty means the rule holds."""
    worker = worker_of(text)
    if worker is None:
        return None  # out of scope, and the caller counts it as such
    sites = sites_in(text)
    if len(sites) != 1:
        return ("starts a task but returns the lease in %d places: " % len(sites)
                + ", ".join("%s() line %d" % (n, l) for n, l in sites))
    if sites[0][0] != worker:
        return ("the one return is in %s() line %d, and the task runs %s()"
                % (sites[0][0], sites[0][1], worker))
    return ""


def selftest():
    """The four shapes, so this check can fail for the reason it exists.

    Each case is a whole file's text: a task and its worker, plus whatever the case is about. A case that
    stops failing when the rule is broken is not a check, and a case that passes on text with no return at
    all would be the 19 Dec defect again - a return through give_back counted as no return.
    """
    head = "static void work(void *arg) {\n    (void)arg;\n"
    tail = "}\nstatic void start(void) {\n    hb_task_start(&s_task, \"scan\", work, NULL, 6144, 4);\n}\n"
    cases = [
        ("one return through release in the worker", head + "    hb_hal_radio_release(&s_lease);\n" + tail, ""),
        ("one return through give_back in the worker", head + "    hb_hal_radio_give_back(&s_lease, &s_held, \"x\");\n" + tail, ""),
        ("no return at all", head + "    do_work();\n" + tail, "0 places"),
        ("two returns", head + "    hb_hal_radio_give_back(&s_lease, &s_held, \"x\");\n"
                               "    hb_hal_radio_release(&s_lease);\n" + tail, "2 places"),
        ("the return is outside the worker", head + "    do_work();\n" + tail
         + "static void stop(void) {\n    hb_hal_radio_give_back(&s_lease, &s_held, \"x\");\n}\n",
         "outside the worker"),
        ("an app that starts no task is out of scope",
         "static void stop(void) {\n    hb_hal_radio_release(&s_lease);\n}\n", None),
    ]
    bad = 0
    for what, text, want in cases:
        got = verdict(text)
        if want is None:
            ok = got is None
        elif got is None:
            ok = False
        elif want == "outside the worker":
            ok = "the task runs work()" in got
        else:
            ok = want in got
        print("  %-44s %s%s" % (what, "ok" if ok else "FAIL", "" if ok else "  (%r)" % (got,)))
        bad += 0 if ok else 1
    print("check_release selftest: %d case(s), %d failed" % (len(cases), bad))
    return 1 if bad else 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    bad = []
    checked = 0
    for p in sorted(APPS.glob("*.c")):
        v = verdict(p.read_text())
        if v is None:
            continue
        checked += 1
        if v:
            bad.append(p.name + ": " + v)
    # Q439: no app that starts a task means the parse found nothing, and the success line would read
    # "0 apps start a task".
    if checked == 0:
        print("check_release: no app starts a task - the parse is wrong, not the product")
        return 1
    for b in bad:
        print("check_release: " + b)
    if bad:
        return 1
    print("check_release: %d apps start a task, each returns its lease once, in the worker "
          "(release and give_back both count)" % checked)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
