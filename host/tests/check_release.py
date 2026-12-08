#!/usr/bin/env python3
"""A lease has one releaser, and it is the worker that holds it.

The sentence this replaces: "the worker is the only releaser", which was true of app_wifi by
reading and proved by nothing. The rule is a property of call sites, not of what a thread does, so
it can be checked without linking LVGL: in every app that starts a task, hb_hal_radio_release()
appears once, and that one site is inside the function the task runs.

Where a file starts a task and releases in more than one place, the check names every site, because
the list of names is the thing to narrow until it is one. Apps that never start a task are out of
scope: they hold no worker to be the releaser.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
APPS = ROOT / "components/qareen/src/apps"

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

def main() -> int:
    bad = []
    checked = 0
    for p in sorted(APPS.glob("*.c")):
        text = p.read_text()
        starts = re.findall(r"hb_task_start\s*\(\s*&\s*\w+\s*,\s*\"[^\"]*\"\s*,\s*(\w+)", text)
        if not starts:
            continue
        checked += 1
        worker = starts[0]
        spans = fn_spans(text)
        sites = []
        for m in re.finditer(r"hb_hal_radio_release\s*\(", text):
            for name, a, b in spans:
                if a <= m.start() <= b:
                    sites.append((name, text[:m.start()].count("\n") + 1))
                    break
        if len(sites) != 1:
            bad.append(f"{p.name}: starts a task but releases in {len(sites)} places: "
                       + ", ".join(f"{n}() line {l}" for n, l in sites))
        elif sites[0][0] != worker:
            bad.append(f"{p.name}: the one release is in {sites[0][0]}() line {sites[0][1]}, "
                       f"and the task runs {worker}()")
    # Q439: no app that starts a task means the parse found nothing, and the success line would read
    # "0 apps start a task".
    if checked == 0:
        print("check_release: no app starts a task - the parse is wrong, not the product")
        return 1
    for b in bad:
        print("check_release: " + b)
    if bad:
        return 1
    print(f"check_release: {checked} apps start a task, each releases its lease once, in the worker")
    return 0

if __name__ == "__main__":
    sys.exit(main())
