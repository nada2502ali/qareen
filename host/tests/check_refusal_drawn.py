#!/usr/bin/env python3
"""Q352: a refusal that only logs is invisible on the screen that offered the action.

The rule: a function that offers an action which can be refused - a token install, a trust decision -
has to put the refusal where the operator can see it, after the call that produced it. Logging it is not showing it. The tree has one
string that the render path draws (s_fu_err in app_mission.c) and one note API (hb_app_note); either
counts, and a bare HB_LOGW does not.

An empty set is not a pass: no install call found means the parse or the file changed.

Wiring, for whoever lands it: add `refusal-drawn="python3 ../tests/check_refusal_drawn.py"` to the
gate list in host/render/Makefile and to docs-check beside the other checks.
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2])
SRC = ROOT / "components/qareen/src"

OFFERS = ("hb_scope_install_token(", "hb_scope_install_token_file(",
          "hb_trust_accept(", "hb_trust_verify(")
DRAWN = ("hb_app_note(", "lv_label_set_text(", "lv_label_set_text_fmt(", "s_fu_err", "s_note",
         "snprintf(s_")


def enclosing(lines, at):
    for i in range(at - 1, -1, -1):
        t = lines[i].rstrip()
        if re.match(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\([^;]*\)\s*$", t):
            m = re.search(r"\b([a-z_][\w]*)\s*\(", t)
            return (m.group(1) if m else "?"), i
    return "?", 0


def body_range(lines, start):
    """The enclosing function as a line range: where its opening brace is, and where it closes."""
    j = start
    while j < len(lines) and "{" not in lines[j]:
        j += 1
    depth = 0
    for k in range(j, len(lines)):
        depth += lines[k].count("{") - lines[k].count("}")
        if depth == 0 and k > j:
            return j, k
    return j, len(lines) - 1


def main():
    sites = []
    for path in sorted(SRC.rglob("*.c")):
        text = path.read_text(encoding="utf-8", errors="replace")
        lines = text.splitlines()
        for i, line in enumerate(lines, 1):
            if any(o in line for o in OFFERS):
                name, start = enclosing(lines, i)
                _brace, close = body_range(lines, start)
                # The draw has to come AFTER the call that can be refused, not merely exist in the same function.
                # The first version read the whole function body, and the mission page draws three other strings
                # before this call - so a plant that deleted the refusal's own draw left two others in the body and
                # the check stayed green. That is a check looking at a wider region than its claim.
                sites.append((path, i, name, "\n".join(lines[i - 1:close + 1])))
    if not sites:
        print("check_refusal_drawn: no install or trust call found - the parse or the tree changed, "
              "and an empty set is not a pass")
        return 1
    # The implementation of an offer is not a surface that offers it: hb_scope_install_token_file() calls the other
    # overload to do the work, and demanding that it draw would be asking the core to paint a screen. The sites that
    # matter are its callers.
    core = {o[:-1] for o in OFFERS}
    sites = [t for t in sites if t[2] not in core]
    if not sites:
        print("check_refusal_drawn: every site found was an offer's own implementation - the callers were not "
              "found, and an empty set is not a pass")
        return 1
    bad = []
    for path, line, name, b in sites:
        # A console effect body prints to the console, and the console is a surface an operator reads.
        # Only a page has to draw: its refusal would otherwise exist in a log nobody on the device sees.
        if name.startswith("body_") and "hb_console" in str(path):
            continue
        if not any(d in b for d in DRAWN):
            bad.append((path.relative_to(ROOT), line, name))
    for p, line, name in bad:
        print("check_refusal_drawn: %s:%d %s() offers an action that can be refused and puts the "
              "refusal nowhere an operator can see it" % (p, line, name))
    if bad:
        print("check_refusal_drawn: %d of %d refusal sites are log-only" % (len(bad), len(sites)))
        return 1
    print("check_refusal_drawn: %d refusal sites, every one draws its refusal" % len(sites))
    return 0


if __name__ == "__main__":
    sys.exit(main())
