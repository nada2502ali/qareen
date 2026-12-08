#!/usr/bin/env python3
"""the count-before-append row18: one assignment site for the assessment id.

The id is the only handle tying a screen, a log line and an evidence record to one assessment. It is
assigned once, in hb_scope_begin, and every other path keeps what it was given. The defect this
replaces assigned a second id inside the token install, so a scope requested as ASM-0001 was
authorised as ASM-0002 and the records written between carried ASM-0001 with token:none.

The check reads hb_scope.c: every write into s_scope.id has to sit in hb_scope_begin. A second site
anywhere else fails, naming the line. An empty set is not a pass - no write found means the parse or
the file changed.

Wiring, for whoever lands it: add `scope-id="python3 ../tests/check_scope_id.py"` to the gate list in
host/render/Makefile and to docs-check beside the other checks.
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2])
SRC = ROOT / "components/qareen/src/core/hb_scope.c"

WRITE = re.compile(r"(?:snprintf\s*\(\s*s_scope\.id|strcpy\s*\(\s*s_scope\.id|memcpy\s*\(\s*s_scope\.id|s_scope\.id\s*\[[^\]]*\]\s*=)")


def enclosing(lines, at):
    for i in range(at - 1, -1, -1):
        t = lines[i].rstrip()
        if re.match(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\([^;]*\)\s*$", t):
            m = re.search(r"\b([a-z_][\w]*)\s*\(", t)
            return m.group(1) if m else "?"
    return "?"


def body(lines, at):
    """The text of the function a line sits in, from its header to its closing brace."""
    for i in range(at - 1, -1, -1):
        if re.match(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\([^;]*\)\s*$", lines[i].rstrip()):
            j = i
            while j < len(lines) and "{" not in lines[j]:
                j += 1
            depth = 0
            for k in range(j, len(lines)):
                depth += lines[k].count("{") - lines[k].count("}")
                if depth == 0 and k > j:
                    return "\n".join(lines[i:k + 1])
            return "\n".join(lines[i:])
    return ""


def main():
    lines = SRC.read_text(encoding="utf-8").splitlines()
    sites = [(n, enclosing(lines, n), l) for n, l in enumerate(lines, 1) if WRITE.search(l)]
    if not sites:
        print("check_scope_id: no write into s_scope.id found - the parse or the file changed, and an "
              "empty set is not a pass")
        return 1
    # The token install keeps the id it was given and only mints one when there was none: that is the
    # keep_id guard, and it is the shape the count-before-append row18's fix is made of. A write anywhere else is a second id.
    def guarded(n, f, line):
        # Q485: the excuse used to be "this function has the keep_id shape", which excused ANY id write
        # inside the install - including a second mint, which is exactly the defect the count-before-append row18 removed. The
        # write itself has to be the restore: it names keep_id and it does not mint a number.
        if f == "hb_scope_begin":
            return True
        b = body(lines, n)
        shape = "keep_id[0]" in b and "memset(&s_scope, 0, sizeof(s_scope))" in b
        restores = "keep_id" in line
        # A mint is allowed only where the function has already tested that there was no id to keep:
        # the else of `if (keep_id[0])`. Any other mint is a second id, which is the count-before-append row18's defect.
        mints = ("ASM-%04u" in line) or ("++s_seq" in line)
        guarded_mint = mints and any("keep_id[0]" in lines[k] for k in range(max(0, n - 4), n - 1))
        return shape and (restores or guarded_mint) and (not mints or guarded_mint)

    bad = [(n, f) for n, f, _l in sites if not guarded(n, f, _l)]
    for n, f, _l in sites:
        print("check_scope_id: hb_scope.c:%d %s() %s" % (n, f,
              "assigns the id" if f == "hb_scope_begin" else
              ("assigns it only when there was none (keep_id guard)" if guarded(n, f, _l)
               else "assigns the id outside hb_scope_begin with no keep_id guard")))
    if bad:
        print("check_scope_id: %d of %d id writes are outside hb_scope_begin" % (len(bad), len(sites)))
        return 1
    print("check_scope_id: %d id write site(s), all in hb_scope_begin" % len(sites))
    return 0


if __name__ == "__main__":
    sys.exit(main())
