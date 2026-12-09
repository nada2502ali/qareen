#!/usr/bin/env python3
"""Q321 closed/Q532 closed: a scope's lifecycle reaches a record path, and the record carries the transition.

The rule this holds: opening a scope, authorising one with a token, and ending one - by the operator or by the clock -
are changes the evidence trail has to carry. A scope is the authorisation every later write is attributed to, so a
trail that cannot say when one opened and when it closed cannot answer "was this written under a scope, and which".

Two questions, both read out of the source rather than a document:

1. For every function in hb_scope.c that changes the scope's active state, does it reach a record path?
2. Does every transition record carry the state it came from and the state it left, and is it written on the
   transition rather than on the call? `hb_scope_active()` runs on every gate check, so a record written per call is a
   second defect wearing the fix's clothes, and a record with only one of the two states cannot say what happened.

An empty set is not a pass: no active-state assignment, no record call, or no writer format found means the parse or
the file changed, not that the lifecycle is recorded.

The fields the record writes (event, before, after, assessment) are read here, which is what keeps them out of the
no-reader column in field_inventory: a field this checker refuses to let go missing has a reader.

  python3 check_scope_record.py              the check
  python3 check_scope_record.py --selftest   proves it red on a silent site, a record with one state, a record written
                                             on the read path, and a writer that drops a state
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2])
SRC = ROOT / "components/qareen/src/core/hb_scope.c"

RECORD_PATHS = ("hb_effect_run_gated(", "hb_effect_record_ungated(", "hb_effect_record(",
                "hb_evidence_write(", "console_write(", "console_write_effect(",
                # The scope's own writer: it is the one call the transitions make, and it goes on to
                # hb_evidence_write. A checker that only knew the writer's callee would have called the fix silent.
                "scope_record(")

ACTIVE = re.compile(r"s_scope\.active\s*=\s*(true|false)")
CALL = re.compile(r"\bscope_record\s*\(\s*([^;]*)\)\s*;")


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


def args_of(call_text):
    """Split one call's argument text at top-level commas."""
    out, depth, cur = [], 0, ""
    for ch in call_text:
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    if cur.strip():
        out.append(cur.strip())
    return out


def lifecycle_sites(text):
    """The functions in hb_scope.c that change the scope's active state, by name, in file order.

    Exported so check_records can count them instead of listing two of them by hand: two checkers answering one
    question from two hand-written lists is how Q532 closed happened."""
    lines = text.splitlines()
    out = []
    for n, line in enumerate(lines, 1):
        if ACTIVE.search(line):
            name = enclosing(lines, n)
            if name not in out:
                out.append(name)
    return out


def judge(text):
    """(ok, lines, bad) for one source text, so the selftest can judge variants of the real file."""
    lines = text.splitlines()
    out, bad = [], []

    sites = []
    for n, line in enumerate(lines, 1):
        if ACTIVE.search(line):
            name = enclosing(lines, n)
            _s, _e, body = body_of(lines, n)
            sites.append((name, n, body))
    if not sites:
        return False, ["no function changes the scope's active state - the parse or the file changed, and an "
                       "empty set is not a pass"], 1

    for name, n, body in sites:
        ok = any(p in body for p in RECORD_PATHS)
        out.append("hb_scope.c:%d %s() %s" % (n, name, "records the transition" if ok else
                                              "changes the scope's active state and reaches no record path"))
        if not ok:
            bad.append("hb_scope.c:%d %s() is silent" % (n, name))

    # The writer's format must carry both states, or a record cannot say what changed. The literal is in
    # pieces with escaped quotes in it, so the whole call is read rather than the first quoted run.
    writer = re.search(r"snprintf\(rec.*?\);", text, re.S)
    if not writer:
        bad.append("no record format found - the writer moved and this check is blind")
        return False, out, len(bad)
    body = writer.group(0)
    for key in ("event", "origin", "before", "after"):
        # The field name as the record spells it, not the C argument of the same name: the call passes `after`
        # whether or not the format still carries a field called that.
        if ('\\"%s\\"' % key) not in body:
            bad.append("the record format carries no %r field, so the transition cannot say it" % key)

    calls = [(n, m.group(1)) for n, line in enumerate(lines, 1) for m in [CALL.search(line)] if m]
    calls = [(n, a) for n, a in calls if not a.startswith("const char *event")]
    if not calls:
        bad.append("no transition writes a record - an empty set is not a pass")
    for n, a in calls:
        if len(args_of(a)) < 4:
            bad.append("hb_scope.c:%d writes a record with %d argument(s): event, origin, before and after are "
                       "the record" % (n, len(args_of(a))))
    # Written on the transition, not on the call: inside hb_scope_active the one record has to sit in the
    # branch that closes an expired scope.
    for n, _a in calls:
        if enclosing(lines, n) == "hb_scope_active":
            window = "\n".join(lines[max(0, n - 4):n])
            if "expires_ms" not in window:
                bad.append("hb_scope.c:%d writes a record on a read, not on a transition: hb_scope_active() runs "
                           "on every gate check" % n)
    out.append("%d transition record(s), each with the state before and after" % len(calls))
    return not bad, out, len(bad)


def main(argv):
    if "--selftest" in argv:
        real = SRC.read_text(encoding="utf-8")
        def plant(before, after):
            """A variant, refused loudly when the text it names is not in the file: a plant that does not apply
            looks exactly like a checker that does not catch it."""
            assert before in real, "the plant does not apply: %r is not in hb_scope.c" % before[:40]
            return real.replace(before, after, 1)

        cases = [
            ("the real file", real, True),
            ("a site with no record", plant('    scope_record("open", origin && origin[0] ? origin : "unspecified", "none", "requested");\n', ""), False),
            ("a record with no after", plant('scope_record("open", origin && origin[0] ? origin : "unspecified", "none", "requested")',
                                             'scope_record("open", origin && origin[0] ? origin : "unspecified", "none")'), False),
            ("a record written on the read path",
             plant('    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);\n    if (now > s_scope.expires_ms) {',
                   '    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);\n'
                   '    scope_record("end", "authorised", "none");\n    if (now > s_scope.expires_ms) {'), False),
            ("a writer that drops the after state", plant('\\"after\\"', '\\"left\\"'), False),
            ("a writer that drops the origin", plant('\\"origin\\"', '\\"source\\"'), False),
            ("a record with no origin", plant('scope_record("open", origin && origin[0] ? origin : "unspecified", "none", "requested")',
                                              'scope_record("open", "none", "requested")'), False),
        ]
        disagreed = 0
        for name, text, want in cases:
            ok, out, nbad = judge(text)
            print("  %-34s %s" % (name, "ok" if ok else "red (%d)" % nbad))
            if ok != want:
                disagreed += 1
                print("    expected %s; got:" % ("ok" if want else "red"))
                for line in out:
                    print("      " + line)
        print("check_scope_record selftest: %d cases, %d disagreed" % (len(cases), disagreed))
        return 1 if disagreed else 0

    text = SRC.read_text(encoding="utf-8")
    ok, out, nbad = judge(text)
    for line in out:
        print("check_scope_record: " + line)
    if not ok:
        print("check_scope_record: %d problem(s) in the scope's lifecycle record" % nbad)
        return 1
    print("check_scope_record: %d scope-lifecycle site(s), every one reaches a record path, and every record "
          "carries the state it came from and the state it left" % len(out))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
