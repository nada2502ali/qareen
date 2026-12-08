#!/usr/bin/env python3
"""The read-back proof scan: does an effect prove its write by reading the store, or by reading
back the value it just wrote?

FIRST RUN, RECORDED: without narrowing to proof contexts it reported 30 sites, and 27 of them
were LVGL layout code (lv_obj_set_width then lv_obj_get_width) - a legitimate measurement, not a
proof. Version two looks only inside a function that calls hb_effect_proof_set.

It looks inside one function for a setter call followed by a getter for the same thing:
  hb_config_set_bool("xfer_on", on)   ... then ...   hb_config_get_bool("xfer_on", ...)
  hb_netmgr_set_xfer(true)            ... then ...   hb_netmgr_xfer_enabled()
A hit is not a defect: reading back a RAM setter is fine when the function's job is the RAM
state. A hit is a place where the proof's source has to be read and named.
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


SETCFG = re.compile(r'hb_config_set_(str|bool|int)\s*\(\s*"([a-z0-9_]+)"')
GETCFG = re.compile(r'hb_config_get_(str|bool|int)\s*\(\s*"([a-z0-9_]+)"')
CALL   = re.compile(r'\b([a-z_][a-z0-9_]*)\s*\(')
FUNC   = re.compile(r'^[A-Za-z_][A-Za-z0-9_ \*]*?\b([A-Za-z_][A-Za-z0-9_]*)\s*\(')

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

def functions(path):
    raw = _need(path).split('\n')
    out, cur, depth, in_block = [], None, 0, False
    for i, ln in enumerate(raw, 1):
        code, in_block = strip_noise(ln, in_block)
        if cur is None:
            m = FUNC.match(ln)
            if m and not ln.rstrip().endswith(';') and ln[:1] not in ('#', ' ', '\t'):
                cur = [m.group(1), i, [(i, code, ln)]]; depth = code.count('{') - code.count('}'); continue
        else:
            cur[2].append((i, code, ln))
            if depth == 0 and code.rstrip().endswith(';') and '{' not in ''.join(c for _, c, _ in cur[2]):
                cur = None; continue
            depth += code.count('{') - code.count('}')
            if depth <= 0 and '{' in ''.join(c for _, c, _ in cur[2]):
                out.append(cur); cur = None
    return out

hits = 0
unproved = []
for dirpath, _, files in os.walk(sys.argv[1]):
    if '/tests' in dirpath or '/vendor' in dirpath: continue
    for fn in sorted(files):
        if not fn.endswith('.c'): continue
        p = os.path.join(dirpath, fn)
        for name, start, body in functions(p):
            txt = '\n'.join(c for _, c, _ in body)
            if 'hb_effect_proof_set' not in txt: continue
            # config keys written then read
            sets = {}
            for i, c, _ in body:
                for m in SETCFG.finditer(c): sets.setdefault(m.group(2), i)
            for key, si in sets.items():
                proved = False
                for i, c, _ in body:
                    if i <= si: continue
                    if re.search(r'hb_config_get_(str|bool|int)\s*\(\s*"%s"' % re.escape(key), c):
                        proved = True
                        print("%s:%d  %s" % (p.split('qareen-a351453/')[-1], i, name))
                        print("   write %d: hb_config_set for key \"%s\"" % (si, key))
                        print("   proof %d: %s" % (i, c.strip()[:90]))
                        hits += 1
                if not proved:
                    print("%s:%d  %s: hb_config_set for key \"%s\" with no read-back in the same function"
                          % (p.split('qareen-a351453/')[-1], si, name, key))
                    unproved.append((name, si, key))
            # setter then a getter whose name carries the same token
            for i, c, _ in body:
                for m in re.finditer(r'\b([a-z_][a-z0-9_]*)set_([a-z0-9_]+)\s*\(', c):
                    pre, tok = m.group(1), m.group(2)
                    for j, c2, _ in body:
                        if j <= i: continue
                        for m2 in re.finditer(r'\b(%s[a-z0-9_]*%s[a-z0-9_]*)\s*\(' % (re.escape(pre), re.escape(tok)), c2):
                            if 'set_' in m2.group(1): continue
                            print("%s:%d  %s" % (p.split('qareen-a351453/')[-1], j, name))
                            print("   write %d: %s" % (i, c.strip()[:80]))
                            print("   proof %d: %s" % (j, c2.strip()[:90]))
                            hits += 1
print("--- %d site(s)" % hits)
# A scan that prints its sites and exits 0 is not a check: nothing it finds can turn it red (Q488). A config
# write with no read-back in the same function is the failure, and an empty scan is a failure too.
if not hits and not unproved:
    print("check_readback_proof: no set-then-read site found - nothing was measured")
    sys.exit(1)
if unproved:
    print("check_readback_proof: %d config write(s) with no read-back" % len(unproved))
    sys.exit(1)
sys.exit(0)

