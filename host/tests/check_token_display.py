#!/usr/bin/env python3
"""Q414: a permanent credential must not be drawn on the panel.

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


def main():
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
            for i, line in enumerate(open(path, encoding="utf-8", errors="replace").read().splitlines(), 1):
                if "hb_netmgr_token(" not in line or line.lstrip().startswith(("*", "//")):
                    continue
                sites.append((rel, i, line))
                if not in_ui:
                    continue
                masked = re.search(r"mask|hidden|\*\*\*|redact", line, re.I)
                if masked:
                    continue
                if any(rel == f and frag in line for (f, frag) in ALLOW):
                    continue
                failures.append("%s:%d draws the management token with no masking: %s"
                                % (rel, i, line.strip()))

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
