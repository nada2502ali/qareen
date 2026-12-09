#!/usr/bin/env python3
"""Rule seven as a scan: every distinct result code should have its own sentence somewhere,
and no mapping should give two codes the same one.

It looks only at mapping functions: a function body that mentions three or more distinct
result codes together with string literals. That is what a surface that turns a code into a
sentence looks like, and it is narrow on purpose - a file that mentions a code in a log line
is not a surface.

Reports:
  MAPPING   function -> the codes it gives an explicit sentence to
  UNCOVERED a code no mapping function mentions at all: no surface can distinguish it
  SHARED    two codes a single mapping gives the same sentence
"""
import re, sys, os, collections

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


root = sys.argv[1]
hdr = os.path.join(root, 'components/qareen/src/core/hb_types.h')
codes = sorted(set(re.findall(r'\bHB_ERR[A-Z0-9_]*\b', _need(hdr))))
codes = [c for c in codes if c != 'HB_ERR'] + ['HB_OK']

def strip_noise(ln, in_block):
    out, i = '', 0
    while i < len(ln):
        if in_block:
            j = ln.find('*/', i)
            if j < 0: return out, True
            i = j + 2; in_block = False; continue
        if ln.startswith('/*', i): in_block = True; i += 2; continue
        if ln.startswith('//', i): break
        if ln[i] == '"':
            j = i + 1
            while j < len(ln) and ln[j] != '"':
                if ln[j] == '\\': j += 1
                j += 1
            out += ln[i:j+1]; i = j + 1; continue
        out += ln[i]; i += 1
    return out, in_block

FUNC = re.compile(r'^[A-Za-z_][A-Za-z0-9_ \*]*?\b([A-Za-z_][A-Za-z0-9_]*)\s*\(')

def functions(path):
    raw = _need(path).split('\n')
    out, cur, depth, in_block = [], None, 0, False
    for i, ln in enumerate(raw, 1):
        code, in_block = strip_noise(ln, in_block)
        if cur is None:
            m = FUNC.match(ln)
            if m and not ln.rstrip().endswith(';') and ln[:1] not in ('#', ' ', '\t'):
                cur = [m.group(1), i, [(i, code)]]; depth = code.count('{') - code.count('}'); continue
        else:
            cur[2].append((i, code))
            if depth == 0 and code.rstrip().endswith(';') and '{' not in ''.join(l for _, l in cur[2]):
                cur = None; continue
            depth += code.count('{') - code.count('}')
            if depth <= 0 and '{' in ''.join(l for _, l in cur[2]):
                out.append(cur); cur = None
    return out

covered = set(); maps = []
for dirpath, _, files in os.walk(os.path.join(root, 'components/qareen')):
    if '/tests' in dirpath or '/vendor' in dirpath: continue
    for fn in sorted(files):
        if not fn.endswith(('.c', '.h')): continue
        p = os.path.join(dirpath, fn)
        for name, start, body in functions(p):
            txt = '\n'.join(l for _, l in body)
            if txt.count('"') < 2: continue
            seen = sorted(set(re.findall(r'\bHB_(?:ERR[A-Z0-9_]*|OK)\b', txt)))
            if len(seen) < 3: continue
            # sentences: case labels and ternary arms
            pairs = []
            for m in re.finditer(r'case\s+(HB_[A-Z0-9_]+)\s*:(.{0,300}?)("(?:[^"\\]|\\.)*")', txt, re.S):
                pairs.append((m.group(1), m.group(3)))
            for m in re.finditer(r'(HB_[A-Z0-9_]+)\s*==\s*[A-Za-z_][A-Za-z0-9_]*\s*\?\s*("(?:[^"\\]|\\.)*")', txt):
                pairs.append((m.group(1), m.group(2)))
            for m in re.finditer(r'[A-Za-z_][A-Za-z0-9_]*\s*==\s*(HB_[A-Z0-9_]+)\s*\?\s*("(?:[^"\\]|\\.)*")', txt):
                pairs.append((m.group(1), m.group(2)))
            if len(pairs) < 3: continue
            covered.update(c for c, _ in pairs)
            maps.append((p.split('qareen-a351453/')[-1], name, seen, pairs))

for short, name, seen, pairs in maps:
    by = collections.defaultdict(set)
    for c, s in pairs: by[c].add(s)
    dup = {s: cs for s, cs in ((s, [c for c, ss in by.items() if s in ss]) for s in set().union(*by.values())) if len(cs) > 1}
    print("MAPPING %s:%s" % (short, name))
    print("   sentences for %d code(s): %s" % (len(by), ", ".join(sorted(by))))
    for s, cs in dup.items():
        print("   SHARED %s <- %s" % (s[:50], ", ".join(sorted(cs))))
un = [c for c in codes if c not in covered]
print("\n--- %d mapping function(s), %d code(s) with a sentence somewhere, %d uncovered"
      % (len(maps), len(covered), len(un)))
if un:
    print("UNCOVERED: %s" % ", ".join(un))
else:
    print("check_state_sentences: %d mapping function(s), every one of the %d code(s) has a sentence somewhere a "
          "surface reads" % (len(maps), len(codes)))
# Q479: this printed an uncovered code and exited 0, so the one code no surface could explain was the one
# the check called green. A check that cannot fail is not a check.
if not maps:
    print("check_state_sentences: no mapping function found - nothing was measured")
    sys.exit(1)
if un:
    print("check_state_sentences: %d code(s) with no sentence anywhere a surface reads" % len(un))
    sys.exit(1)
sys.exit(0)
