#!/usr/bin/env python3
"""a closed finding: a permanent credential does not travel in a URL.

The management token is per-device and permanent (Q359). hb_web.c reads it from the query string
(hb_query_key_value(q, "token", ...)) and the index page writes it into its own links ("/status?token=TOKEN"), so
the credential lands in browser history, in the address bar, in any recording of the request line and in the
Referer of anything the page links to. Over plain HTTP on the device's own AP, that is the weakest possible
carrier for the strongest credential the device has.

This checker holds the rule for the next edit as much as for this one: the token may be compared against a header
the client sends, and it may be held in memory, but it may not be parsed out of a URL and it may not be written
into a page.

Exit 1 on a query-string read of the token, on a token placeholder in a served string, or on a scan that finds
neither the comparison nor the page (an empty scan is not a pass).
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", "/tmp/b/a7")
SRC = os.path.join(ROOT, "components/qareen/src")

QUERY_READ = re.compile(r"hb_query_key_value\s*\([^;]*\"token\"", re.S)
# A query-string fragment, not the word "token": hb_app.c writes "token=%s" into a launch RECORD, naming the
# scope token's id, which is a field in a record and not a credential in a URL.
PAGE_TOKEN = re.compile(r"[?&]token=")
HEADER_READ = re.compile(r"httpd_req_get_hdr_value_str")


def line_is_comment(text, pos):
    """A comment that quotes the old defect is not the defect: the Q156 closed note spells "?token=" to explain it."""
    start = text.rfind("\n", 0, pos) + 1
    end = text.find("\n", pos)
    line = text[start:end if end != -1 else len(text)].strip()
    return line.startswith(("*", "//", "/*"))


def main():
    if not os.path.isdir(SRC):
        print("check_web_token_transport: no source at %s" % SRC)
        return 1
    failures, seen_compare, seen_header = [], 0, 0
    for dirpath, _dirs, files in os.walk(SRC):
        for fn in sorted(files):
            if not fn.endswith((".c", ".h")):
                continue
            path = os.path.join(dirpath, fn)
            rel = os.path.relpath(path, ROOT)
            text = open(path, encoding="utf-8", errors="replace").read()
            if "hb_netmgr_token()" in text:
                seen_compare += 1
            if HEADER_READ.search(text):
                seen_header += 1
            for m in QUERY_READ.finditer(text):
                if line_is_comment(text, m.start()):
                    continue
                line = text.count("\n", 0, m.start()) + 1
                failures.append("%s:%d reads the management token from the query string - a permanent credential "
                                "in a URL is recorded by every hop" % (rel, line))
            for m in PAGE_TOKEN.finditer(text):
                if line_is_comment(text, m.start()):
                    continue
                line = text.count("\n", 0, m.start()) + 1
                failures.append("%s:%d writes the token into a served string - the page hands the credential to "
                                "history and to the Referer header" % (rel, line))

    if not seen_compare:
        failures.append("no call site of hb_netmgr_token() was found - the scan found nothing to check")
    if not seen_header:
        failures.append("no handler reads a request header at all (%s found none), so there is no place a token "
                        "could be carried except the URL" % HEADER_READ.pattern)

    for f in failures:
        print("  FAIL " + f)
    print("check_web_token_transport: %d file(s) use the token, %d file(s) read a header, %d failed"
          % (seen_compare, seen_header, len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
