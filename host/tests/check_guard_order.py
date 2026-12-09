#!/usr/bin/env python3
# FIRST RUN, RECORDED: version one split functions by counting braces without stripping string
# literals, so hb_evidence_write ended at its first JSON format string and the scan reported 0 sites
# on a tree that contains one; version two matched the function signature as its first effect and
# reported the bound at :433 as a guard after a write 100 lines later. Both were no information.
"""Q370 closed's rule as a scan: a length or validity check that sits after the first effect in the
same function. The failure it finds is Q370 closed itself - the guard exists, it is correct, and it
runs after the write it was meant to prevent, so its refusal leaves an orphan behind.
A hit is not a defect. A hit is a place where the order has to be read and said out loud.
"""
import re, sys, os

# Two ways in, because the runner has one: QAREEN_ROOT names the tree for most checkers, and these three read
# sys.argv[1]. Accepting both means a caller cannot get a traceback for using the other convention.
import os as _os
import sys as _sys
if len(_sys.argv) < 2 and _os.environ.get("QAREEN_ROOT"):
    _sys.argv.append(_os.environ["QAREEN_ROOT"])



def _need(p):
    """A checker that cannot read its input has no result. Say so by name, and exit 2 so a gate can tell
    "could not run" from "ran and found nothing" - an IndexError traceback is neither."""
    import os
    import sys
    if not os.path.exists(p):
        print("NOT RUN: %s is not in this tree" % p)
        sys.exit(2)
    return open(p, encoding="utf-8", errors="replace").read()


EFFECT = re.compile(r'(\bfopen\s*\([^;]*"(wb|ab|w|a)"|\bwrite_artifact_atomic\s*\(|\brename\s*\(|\bremove\s*\(|\bunlink\s*\(|\bmkdir\s*\(|\bfwrite\s*\(|\bhb_chain_append\s*\(|\bchain_save\s*\(|\bhb_evidence_write\s*\()')
CHECK  = re.compile(r'(>=|<=|>|<)\s*(sizeof|[A-Z_][A-Z0-9_]*(MAX|CAP|LEN|SIZE|LIMIT))')
FUNC   = re.compile(r'^[A-Za-z_][A-Za-z0-9_ \*]*?\b([A-Za-z_][A-Za-z0-9_]*)\s*\(')


def strip_noise(ln, in_block):
    out = ''
    i = 0
    while i < len(ln):
        if in_block:
            j = ln.find('*/', i)
            if j < 0: return out, True
            i = j + 2; in_block = False; continue
        if ln.startswith('/*', i):
            in_block = True; i += 2; continue
        if ln.startswith('//', i):
            break
        if ln[i] == '"':
            i += 1
            while i < len(ln) and ln[i] != '"':
                if ln[i] == '\\': i += 1
                i += 1
            i += 1; out += '""'; continue
        if ln[i] == "'":
            i += 1
            while i < len(ln) and ln[i] != "'":
                if ln[i] == '\\': i += 1
                i += 1
            i += 1; out += "''"; continue
        out += ln[i]; i += 1
    return out, in_block

def functions(path):
    lines = _need(path).split('\n')
    out, cur, depth = [], None, 0
    in_block = False
    for i, ln in enumerate(lines, 1):
        code, in_block = strip_noise(ln, in_block)
        if cur is None:
            m = FUNC.match(ln)
            if m and not ln.rstrip().endswith(';') and ln[:1] not in ('#', ' ', '\t'):
                cur = [m.group(1), i, [(i, ln)]]
                depth = code.count('{') - code.count('}')
                continue
        else:
            cur[2].append((i, ln))
            if depth == 0 and code.rstrip().endswith(';') and '{' not in ''.join(l for _, l in cur[2]):
                cur = None
                continue
            depth += code.count('{') - code.count('}')
            if depth <= 0 and '{' in ''.join(l for _, l in cur[2]):
                out.append(cur); cur = None
    return out

hits = 0
SITES = []


def rel_of(p):
    """The path as the tree names it, so an allowlist entry is a path a reader can find."""
    for marker in ("/host/", "/components/"):
        k = p.find(marker)
        if k >= 0:
            return p[k + 1:]
    return p


# A scan that stops at the first site cannot see a second one, so the ordering Q487 closed is about is asserted directly:
# in these functions a named build must come before the function's first effect, not merely be bounded somewhere.
ORDER = {
    ("components/qareen/src/core/hb_evidence.c", "hb_evidence_write"): (
        "const int mlen = meta_format(",
        "the record's metadata is built into its buffer, and bounded, before anything is created - so a record "
        "whose metadata does not fit cannot leave an artifact on the card"),
}
order_seen = []

nf = 0
for root, _, files in os.walk(sys.argv[1]):
    if '/tests' in root or '/vendor' in root: continue
    for fn in sorted(files):
        if not fn.endswith('.c'): continue
        p = os.path.join(root, fn)
        fs = functions(p); nf += len(fs)
        for name, start, body in fs:
            first_eff = None
            seen_open = False
            for i, ln in body:
                if not seen_open:
                    if '{' in ln: seen_open = True
                    continue
                s = ln.strip()
                if s.startswith('*') or s.startswith('/*') or s.startswith('//'): continue
                if EFFECT.search(ln):
                    first_eff = (i, s[:90]); break
            key = (rel_of(p), name)
            if key in ORDER:
                needle = ORDER[key][0]
                at = None
                for i, ln in body:
                    if needle in ln:
                        at = i
                        break
                order_seen.append((key, at, first_eff[0] if first_eff else None))
            if not first_eff: continue
            for i, ln in body:
                if i <= first_eff[0]: continue
                s = ln.strip()
                if s.startswith('*') or s.startswith('/*') or s.startswith('//'): continue
                if CHECK.search(s):
                    SITES.append((rel_of(p), i, name))
                    print("%s:%d  in %s" % (p.split('qareen-a351453/')[-1], i, name))
                    print("    effect %d: %s" % (first_eff[0], first_eff[1]))
                    print("    check  %d: %s" % (i, s[:90]))
                    hits += 1
                    break
print("--- %d function(s) parsed, %d site(s)" % (nf, hits))
# A scan that lists its sites and exits 0 is not a check (Q489). A site in a file not named here is a failure;
# an entry here that no longer has a site is a failure too, so the list can only shrink.
ALLOW = {
    ("components/qareen/src/core/hb_evidence.c", "hb_evidence_write"): "the only bound the scan still finds is the "
        "index line's own, at the fopen(ipath, \"a\") that follows it: the line is formatted into its buffer and "
        "measured before the file it names is opened, and it cannot be built earlier because it carries the chain "
        "count the append has just produced. The record's own bound is not here any more - Q487 closed moved it above "
        "every effect in this function, and the entry that used to stand here for it was deleted with the site",
    ("host/render/main_render.c", "app_fixture"): "a renderer fixture that writes a frame before it checks the "
                                                 "fixture table's size; nothing on the device depends on it",
    ("host/render/main_render.c", "main"): "the sweep's own output file is opened before the case table's bound "
                                          "is read; a host tool, and the order cannot leave an orphan record",
}
seen = set()
bad = 0
for rel, line_no, fn in SITES:
    if (rel, fn) in ALLOW:
        seen.add((rel, fn))
    else:
        print("%s:%d in %s(): a bound checked after the function's first effect, and no reason recorded for it"
              % (rel, line_no, fn))
        bad += 1
for (key, at, eff) in order_seen:
    if at is None:
        print("%s:%s() no longer contains %r - the ordering this rule is about has no site" % (key[0], key[1], ORDER[key][0]))
        bad += 1
    elif eff is not None and at > eff:
        print("%s:%s() builds %r at line %d, after the function's first effect at line %d - %s"
              % (key[0], key[1], ORDER[key][0], at, eff, ORDER[key][1]))
        bad += 1
for k in ALLOW:
    if k not in seen:
        print("%s:%s() is in the allowlist and no longer has a site - delete the entry" % k)
        bad += 1

if not nf:
    print("check_guard_order: no function parsed - nothing was measured")
    bad += 1
sys.exit(1 if bad else 0)
