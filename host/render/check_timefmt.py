#!/usr/bin/env python3
"""Fail when a source outside the clock's own module formats or reads a time.

Q268 was one function answering with the platform RTC while three of its four callers checked the
state and the fourth did not. The rule that came out of it is that hb_sys.c is the one place that
decides what a defensible time is. This gate keeps the next caller from deciding for itself.

Allowed: src/core/hb_sys.c (it formats, behind its guard) and src/core/hb_time.c (it owns the clock
state and is the only place that may read time(NULL) to answer "what time is it"). Everything else
must ask hb_sys_time_str() or hb_time_unix().

    ./check_timefmt.py [--root ../..]
"""
import argparse, os, re, sys

FORMAT = re.compile(r"\b(strftime|strptime|ctime|asctime|gmtime|gmtime_r|localtime|localtime_r)\s*\(")
READ = re.compile(r"\btime\s*\(\s*(NULL|&)")
ALLOW = {"components/qareen/src/core/hb_sys.c", "components/qareen/src/core/hb_time.c"}
SKIP_DIRS = {"lvgl", "vendor", "__pycache__", "build", "managed_components"}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default="../..")
    a = ap.parse_args()
    root = os.path.abspath(a.root)
    fails = seen = 0
    for base in ("components/qareen", "main"):
        for dirpath, dirnames, files in os.walk(os.path.join(root, base)):
            dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
            for f in sorted(files):
                if not f.endswith(".c"):
                    continue
                path = os.path.join(dirpath, f)
                rel = os.path.relpath(path, root)
                if rel in ALLOW:
                    continue
                seen += 1
                for n, line in enumerate(open(path, errors="replace"), 1):
                    if line.lstrip().startswith(("/*", "*", "//")):
                        continue
                    for rx, what in ((FORMAT, "formats a time"), (READ, "reads the clock")):
                        m = rx.search(line)
                        if m:
                            print("FAIL %s:%d %s directly (%s): %s" %
                                  (rel, n, what, m.group(1), line.strip()[:90]))
                            fails += 1
    if seen == 0:
        print("check_timefmt: no source under %s - an empty set is not a pass (Q499)" % root)
        return 1
    print("check_timefmt: %d sources, %d offenders" % (seen, fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
