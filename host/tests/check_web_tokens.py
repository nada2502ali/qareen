#!/usr/bin/env python3
"""Q156 closed: every handler in hb_web.c checks the device token before it touches the request, and an empty
expected token is never a match.

Two facts, both readable:

  1. every function the URI table registers as a handler calls token_ok(r) before any httpd_req_recv,
     so a handler cannot be reached without the token; and
  2. token_ok refuses when the expected token is empty - the old check compared the request against an
     empty secret, where "?token=" made both sides zero bytes and every handler accepted. That state is
     reachable: a boot where the radio did not come up mints no secrets.

Red at HEAD would be a tree where a handler lost its check or the empty-secret guard went back to
returning true. An empty handler set is a failure: a parse that finds no handlers has measured nothing.

Exit 0 when both hold, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/net/hb_web.c")


def body_of(lines, start):
    depth = 0
    started = False
    for i in range(start, len(lines)):
        depth += lines[i].count("{") - lines[i].count("}")
        if "{" in lines[i]:
            started = True
        if started and depth <= 0:
            return i
    return len(lines) - 1


def main():
    if not os.path.exists(SRC):
        print("check_web_tokens: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    lines = open(SRC, encoding="utf-8", errors="replace").read().splitlines()
    fails = 0

    handlers = []
    for i, l in enumerate(lines):
        m = re.search(r"\.handler\s*=\s*(\w+)", l)
        if m:
            handlers.append((m.group(1), i + 1))
    if not handlers:
        print("check_web_tokens: no handler is registered in hb_web.c - nothing was measured")
        return 1
    # The door the one-time code opens. It is the one handler that must not require the header - it is where a session
    # is created - and it must instead burn the code through the session core, so the handler cannot become a way in
    # that requires nothing. An exempt handler with no exchange in it is a failure, not a skip.
    EXEMPT = {"session_post": "hb_session_exchange", "session_form_get": None}
    for name, at in handlers:
        start = next((i for i, l in enumerate(lines) if re.search(r"\b%s\s*\(\s*httpd_req_t" % re.escape(name), l)), None)
        if start is None:
            print("check_web_tokens: handler %s is registered at hb_web.c:%d and its definition was not found"
                  % (name, at))
            fails += 1
            continue
        end = body_of(lines, start)
        body = lines[start:end + 1]
        if name in EXEMPT:
            if EXEMPT[name] is None:
                # The public form page: the smallest surface an unauthenticated caller can reach. It carries the form
                # and nothing else, so anything that names a file, a count or the device's own state is a failure here.
                leak = [l.strip() for l in body
                        if "hb_store" in l or "hb_netmgr_token" in l or "%d" in l or "hb_hal_storage" in l]
                if leak:
                    print("%s() at hb_web.c:%d is the public page and carries %r - the one surface without a "
                          "credential must stay a form and nothing else" % (name, start + 1, leak[0]))
                    fails += 1
                continue
            if not any(EXEMPT[name] in l for l in body):
                print("%s() at hb_web.c:%d is exempt from the header check and does not call %s() - the door that "
                      "creates sessions would require nothing at all" % (name, start + 1, EXEMPT[name]))
                fails += 1
            continue
        tok = next((n for n, l in enumerate(body) if "token_ok(r)" in l), None)
        recv = next((n for n, l in enumerate(body) if "httpd_req_recv" in l), None)
        if tok is None:
            print("%s() at hb_web.c:%d does not check the token - it is registered at hb_web.c:%d and reachable "
                  "without one" % (name, start + 1, at))
            fails += 1
        elif recv is not None and recv < tok:
            print("%s() at hb_web.c:%d reads the request at line %d before it checks the token at line %d"
                  % (name, start + 1, start + recv + 1, start + tok + 1))
            fails += 1
        else:
            print("%s() at hb_web.c:%d checks the token at line %d before reading the request"
                  % (name, start + 1, start + tok + 1))

    tstart = next((i for i, l in enumerate(lines) if re.search(r"static bool token_ok\(", l)), None)
    if tstart is None:
        print("check_web_tokens: token_ok() not found in %s - nothing was measured" % SRC)
        return 1
    tend = body_of(lines, tstart)
    tbody = lines[tstart:tend + 1]
    guard = any(re.search(r"!\s*want\s*\[0\]|!\s*want\b", l) and "return false" in "".join(tbody[n:n + 2])
                for n, l in enumerate(tbody) if "if (" in l)
    if not guard:
        print("token_ok() at hb_web.c:%d does not refuse an empty expected token - with no secret minted, "
              "\"?token=\" matches and every handler accepts" % (tstart + 1))
        fails += 1
    else:
        print("token_ok() at hb_web.c:%d refuses an empty expected token" % (tstart + 1))

    print("check_web_tokens: %d handler(s), %d failing" % (len(handlers), fails))
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
