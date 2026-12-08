#!/usr/bin/env python3
"""Q321: a scope's lifecycle leaves no record.

The rule this holds: opening a scope, and ending one, is a change the evidence trail has to carry.
A scope is the authorisation every later write is attributed to, so a trail that cannot say when one
opened and when it closed cannot answer "was this written under a scope, and which".

The check reads the source rather than a document. For every function in hb_scope.c that changes the
scope's active state, it asks whether that function reaches a record path - the gate
(hb_effect_run_gated, console_write) or an ungated record (hb_effect_record_ungated,
hb_effect_record) or a direct evidence write (hb_evidence_write).

An empty set is not a pass: no active-state assignment found means the parse or the file changed, not
that the lifecycle is recorded.

Wiring, for whoever lands it: add `scope-record="python3 ../tests/check_scope_record.py"` to the
gate list in host/render/Makefile and to the `docs-check` chain beside the other checks, so the rule
runs with the rest.
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2])
SRC = ROOT / "components/qareen/src/core/hb_scope.c"

RECORD_PATHS = ("hb_effect_run_gated(", "hb_effect_record_ungated(", "hb_effect_record(",
                "hb_evidence_write(", "console_write(", "console_write_effect(")

FUNC = re.compile(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\([^;]*$")
ACTIVE = re.compile(r"s_scope\.active\s*=\s*(true|false)")


def enclosing(lines, at):
    """The function a line sits in: scan back for a definition header (ends with ')', no ';')."""
    for i in range(at - 1, -1, -1):
        t = lines[i].rstrip()
        if re.match(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\([^;]*\)\s*$", t):
            m = re.search(r"\b([a-z_][\w]*)\s*\(", t)
            return m.group(1) if m else "?"
    return "?"


def body_of(lines, at):
    """The text from the function header to the closing brace of that function."""
    for i in range(at - 1, -1, -1):
        if re.match(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\([^;]*\)\s*$", lines[i].rstrip()):
            j = i
            while j < len(lines) and "{" not in lines[j]:
                j += 1
            depth = 0
            for k in range(j, len(lines)):
                depth += lines[k].count("{") - lines[k].count("}")
                if depth == 0 and k > j:
                    return i + 1, k + 1, "\n".join(lines[i:k + 1])
            return i + 1, len(lines), "\n".join(lines[i:])
    return 1, len(lines), "\n".join(lines)


def main():
    text = SRC.read_text(encoding="utf-8")
    lines = text.splitlines()
    sites = []
    for n, line in enumerate(lines, 1):
        if ACTIVE.search(line):
            name = enclosing(lines, n)
            _s, _e, body = body_of(lines, n)
            sites.append((name, n, body))
    if not sites:
        print("check_scope_record: no function changes the scope's active state - the parse or the "
              "file changed, and an empty set is not a pass")
        return 1
    bad = []
    for name, n, body in sites:
        if not any(p in body for p in RECORD_PATHS):
            bad.append((name, n))
    # Every site is listed with its own verdict, so a partial fix is visibly partial rather than a
    # smaller number with no name attached.
    for name, n, body in sites:
        ok = any(p in body for p in RECORD_PATHS)
        print("check_scope_record: hb_scope.c:%d %s() %s" % (n, name,
              "records the transition" if ok else "changes the scope's active state and reaches no record path"))
    if bad:
        print("check_scope_record: %d of %d scope-lifecycle sites are silent" % (len(bad), len(sites)))
        return 1
    print("check_scope_record: %d scope-lifecycle sites, every one reaches a record path"
          % len(sites))
    return 0


if __name__ == "__main__":
    sys.exit(main())
