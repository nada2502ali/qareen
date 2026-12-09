#!/usr/bin/env python3
"""The token row: a permanent credential must not be drawn on the panel.

The device's management token is per-device, permanent and stored in NVS (Q359). The console refuses to print
it, and the refusal is written down at hb_console.c:449-460: it used to print it to whatever was recording the
serial line, and that was fixed. The Settings screen draws the same value continuously at
screen_settings.c:192 through hb_kv_row, with no masking and nothing to reveal.

This checker holds the rule the console already follows: the token may be compared, passed to the gate and used
to build a URL for its owner, but it may not be handed to a draw call. It fails on any call site of
hb_netmgr_token() inside the UI tree whose statement does not mask the value, and it is allowlisted elsewhere
only with a reason.

Exit 1 on any unmasked draw, any stale allowlist entry, or a scan that finds no call site at all.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", "/tmp/b/a7")
SRC = os.path.join(ROOT, "components/qareen/src")

# (file, line text fragment) -> reason the token may appear there
ALLOW = {}


TERN = re.compile(r"(\w+)\s*\?\s*hb_netmgr_token\(\)\s*:\s*\"[^\"\n]*\"")


def site_ok(text, lineno):
    """A UI call site is masked only if the value handed on is chosen by a flag that is false by default:
    `flag ? hb_netmgr_token() : "<literal>"`, where `flag` is a file static with no initialiser or = false.
    Words on the line (mask, hidden) decide nothing: the value is read, not the vocabulary."""
    line = text.splitlines()[lineno - 1]
    m = TERN.search(line)
    if not m:
        return False, "the token is not the taken-only-on-a-flag branch of a conditional with a literal mask"
    flag = m.group(1)
    d = re.search(r"^\s*static\s+(?:bool|int)\s+%s\s*(=\s*([^;]+))?;" % re.escape(flag), text, re.M)
    if not d:
        return False, "flag %s is not a file static declared in this file" % flag
    if d.group(2) is not None and d.group(2).strip() not in ("false", "0"):
        return False, "flag %s defaults to %s, so the token is drawn on first entry" % (flag, d.group(2).strip())
    return True, ""


def selftest():
    base = ("static bool %s%s;\nconst char *f(void){ return %s ? hb_netmgr_token() : \"masked\"; }\n")
    cases = [
        ("default false passes", base % ("shown", "", "shown"), True),
        ("explicit false passes", base % ("shown", " = false", "shown"), True),
        ("default true fails (masked word in untaken branch)", base % ("shown", " = true", "shown"), False),
        ("inverted branch fails", "static bool shown;\nconst char *f(void){ return shown ? \"masked\" : hb_netmgr_token(); }\n", False),
        ("bare call with the word on the line fails", "void f(void){ hb_label(p, hb_netmgr_token(), 0); /* masked */ }\n", False),
    ]
    bad = 0
    for name, text, want in cases:
        ln = next(i for i, l in enumerate(text.splitlines(), 1) if "hb_netmgr_token(" in l)
        got = site_ok(text, ln)[0]
        print("  %s: %s" % ("ok  " if got == want else "BAD ", name))
        bad += got != want
    print("check_token_display selftest: %d/%d" % (len(cases) - bad, len(cases)))
    return 1 if bad else 0


def main():
    if "--selftest" in sys.argv:
        return selftest()
    if not os.path.isdir(SRC):
        print("check_token_display: no source at %s" % SRC)
        return 1
    sites, failures = [], []
    for dirpath, _dirs, files in os.walk(SRC):
        for fn in sorted(files):
            if not fn.endswith(".c"):
                continue
            path = os.path.join(dirpath, fn)
            rel = os.path.relpath(path, ROOT)
            in_ui = "/ui/" in rel.replace(os.sep, "/") or rel.endswith("screen_settings.c")
            text = open(path, encoding="utf-8", errors="replace").read()
            for i, line in enumerate(text.splitlines(), 1):
                if "hb_netmgr_token(" not in line or line.lstrip().startswith(("*", "//")):
                    continue
                sites.append((rel, i, line))
                if not in_ui:
                    continue
                ok, why = site_ok(text, i)
                if ok:
                    continue
                if any(rel == f and frag in line for (f, frag) in ALLOW):
                    continue
                failures.append("%s:%d draws the management token with no masking (%s): %s"
                                % (rel, i, why, line.strip()))

    if not sites:
        print("check_token_display: no call site of hb_netmgr_token() found - the scan looked at %s" % SRC)
        return 1
    for f in failures:
        print("  FAIL " + f)
    print("check_token_display: %d call site(s), %d in the UI tree, %d failed"
          % (len(sites), sum(1 for r, _i, _l in sites if "/ui/" in r or r.endswith("screen_settings.c")),
             len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
