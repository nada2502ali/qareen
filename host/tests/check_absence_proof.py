#!/usr/bin/env python3
"""A branch that reports absence must first prove absence, and a branch that promises presence must have looked.

Rule adopted 2026-12-08 after three defects of one shape in the chain verdicts (Q371 closed, Q377 closed, Q394 closed): the code
collapses "present and unusable" into "absent", or promises a copy it never checked for, and the operator is
told something false about the card.

What this checker does, and what it does not do. It is a static instrument: it finds the sites by verdict name
and requires a positive test in the guard that controls each one. It cannot tell whether the test is the right
test, so a site can pass and still be wrong; no site passes without a test, which is the failure it exists for.

Allowlist. An entry carries its reason and the exact proof text the site rests on, and that text is re-checked
against the code before the site on every run, so an allowlisted site that loses its proof fails the same way an
unproved one does. The list may only shrink: a stale entry, or an entry whose site has since been proved, is a
failure.

Exit 1 on any unproved site, any stale or pointless allowlist entry, or an empty scan.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", "/tmp/b/a7")
SRC = os.path.join(ROOT, "components/qareen/src")

# "there is nothing here" and "nothing signed this"
ABSENCE = {
    "HB_ERR_NO_RECORDS": "nothing is recorded",
    "HB_ERR_CHAIN_UNSIGNED": "nothing signed these records",
}
# the same rule in the other direction: a verdict that promises something is present
PRESENCE = {
    "HB_ERR_CHAIN_UNCHECKED": "a signed head is on the card",
}

PROOF = re.compile(
    r"\b(stat|fopen|opendir|access|exists|strlen|fgets|fread|read|remove|strtoul|"
    r"count|got|hw|nrec|records|n)\b"
)

# (file basename, function, verdict) -> (reason, the proof text the site rests on)
ALLOW = {
    # Migrated 2026-12-09, with the checkpoint parser's wiring. The proof at this site moved from a length to a
    # verdict: the wired code decides whether a checkpoint is present from the parser's own answer about the file
    # (cv compared against HB_CKPT_OK and HB_CKPT_OLD_SHAPE) instead of inferring a shape from a count of fields
    # read. A count is a guess about a shape - a four-byte checkpoint satisfied it - and a verdict is the parser
    # saying what it read. The requirement this entry carries is unchanged: some positive proof of the presence
    # must appear in the function before the site. Only what satisfies it changed.
    ("hb_evidence.c", "hb_evidence_verify", "HB_ERR_CHAIN_UNCHECKED"): (
        "the presence claim rests on the checkpoint that was read and parsed above; the guard is the "
        "key-missing branch and cannot re-test the read without opening the file a second time. The proof is the "
        "parser's verdict, not a count: the token is the identifier rather than the whole comparison because this "
        "checker matches text and the audit does not hold the tree that carries the wiring, so it cannot see the "
        "wiring's spacing. NOT RUN against the wired tree: the builder's run is the proof of this entry, and on a "
        "tree without the wiring the entry fails with the proof-not-before-it message, which is the right answer "
        "there",
        "HB_CKPT_OLD_SHAPE",
    ),
}

SIG = re.compile(r"^(static\s+)?[A-Za-z_][A-Za-z0-9_ \*]*\s+[A-Za-z_][A-Za-z0-9_]*\s*\([^;]*\)\s*$")
NAME = re.compile(r"([A-Za-z_][A-Za-z0-9_]*)\s*\([^;]*\)\s*$")


def functions(lines):
    """[(name, brace_line_index, end_line_index)] for definitions whose body opens right after the signature."""
    starts = []
    for i, l in enumerate(lines):
        if SIG.match(l):
            for j in range(i + 1, min(i + 4, len(lines))):
                if lines[j].strip() == "{":
                    starts.append((i, j))
                    break
    out = []
    for k, (sig, brace) in enumerate(starts):
        m = NAME.search(lines[sig])
        end = starts[k + 1][0] if k + 1 < len(starts) else len(lines)
        if m:
            out.append((m.group(1), brace, end))
    return out


def guard_of(lines, site):
    """The condition of the nearest if/else-if enclosing the site, as text."""
    indent = len(lines[site]) - len(lines[site].lstrip())
    for i in range(site - 1, -1, -1):
        l = lines[i]
        li = len(l) - len(l.lstrip())
        if li < indent and re.search(r"\bif\s*\(", l):
            cond, j = l, i
            while ")" not in cond and j + 1 < len(lines) and j < i + 3:
                j += 1
                cond += " " + lines[j]
            return cond
    return ""


def main():
    if not os.path.isdir(SRC):
        print("check_absence_proof: no source at %s" % SRC)
        return 1

    sites, bodies = [], {}
    for dirpath, _dirs, files in os.walk(SRC):
        for fn in sorted(files):
            if not fn.endswith(".c"):
                continue
            with open(os.path.join(dirpath, fn), encoding="utf-8", errors="replace") as f:
                lines = f.read().splitlines()
            fns = functions(lines)
            for name, brace, end in fns:
                bodies[(fn, name)] = (brace, end, lines)
            for verdict in list(ABSENCE) + list(PRESENCE):
                for i, l in enumerate(lines):
                    if not re.search(r"\breturn\s+%s\s*;" % verdict, l):
                        continue
                    owner = next((n for n, a, b in fns if a < i < b), "?")
                    sites.append({
                        "file": fn, "line": i + 1, "idx": i, "verdict": verdict, "fn": owner,
                        "guard": guard_of(lines, i),
                        "kind": "absence" if verdict in ABSENCE else "presence",
                    })

    if not sites:
        print("check_absence_proof: no absence or presence site found under %s" % SRC)
        return 1

    failures, seen = [], set()
    for s in sites:
        key = (s["file"], s["fn"], s["verdict"])
        seen.add(key)
        if PROOF.search(s["guard"]):
            if key in ALLOW:
                failures.append("%s:%d %s in %s is proved and still allowlisted - the list may only shrink"
                                % (s["file"], s["line"], s["verdict"], s["fn"]))
            continue
        if key in ALLOW:
            reason, token = ALLOW[key]
            brace, _end, lines = bodies.get((s["file"], s["fn"]), (0, 0, []))
            before = "\n".join(lines[brace:s["idx"]])
            if token not in before:
                failures.append("%s:%d %s in %s is allowlisted but the proof it names is not before it "
                                "(%r) - the entry no longer describes the code"
                                % (s["file"], s["line"], s["verdict"], s["fn"], token))
            continue
        failures.append("%s:%d %s in %s reports %s with no positive test in its guard: %r"
                        % (s["file"], s["line"], s["verdict"], s["fn"], s["kind"], s["guard"].strip()))

    for key in ALLOW:
        if key not in seen:
            failures.append("allowlist entry %s in %s no longer matches a site - a stale entry is a failure"
                            % (key[2], key[1]))

    for f in failures:
        print("  FAIL " + f)
    absence = sum(1 for s in sites if s["kind"] == "absence")
    print("check_absence_proof: %d sites (%d absence, %d presence), %d allowlisted, %d failed"
          % (len(sites), absence, len(sites) - absence, len(ALLOW), len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
