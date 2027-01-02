#!/usr/bin/env python3
"""Q220 closed: every web refusal answered 401, so a correct token with the transfer switch off was told its
credentials were wrong and counted in the attack total.

What this reads, and what it would be fooled by (method rule 8). It reads hb_web.c as text. A refusal is a call
to a wrapper whose definition sets a status, and the wrapper's status is resolved from that definition - one
level of indirection, which is how the three statuses are written today. It would be fooled by a second
indirection (a wrapper calling a wrapper) or by a status set through a macro: either would leave a site it
classified by its wrapper's name while the code answered something else. It refuses to guess: a refusal site
whose condition it cannot classify fails the check rather than defaulting to 401, which is the defect.

Three facts:
  1. a site that refuses because token_ok() failed answers 401;
  2. a site that refuses after the token matched - the transfer switch off, the gate refusing - answers 403;
  3. a request this server cannot read (a name that is not a name) answers 400;
and each of the three counts in its own counter, because one total cannot answer "is someone guessing the token"
and "is the operator asking for a page that is off" at the same time.

Exit 0 when all hold, 1 otherwise. No refusal site at all is a failure: a parse that finds none has measured
nothing.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/net/hb_web.c")

if not os.path.exists(SRC):
    print("NOT RUN: %s is not in this tree" % SRC)
    sys.exit(2)

text = open(SRC, encoding="utf-8", errors="replace").read()
lines = text.splitlines()

# 1. the refusal statuses come from the wrappers, through one setter.
literals = [(i, ln.strip()) for i, ln in enumerate(lines, 1)
            if re.search(r'httpd_resp_set_status\(r,\s*"(401|403)', ln)]
if literals:
    print("check_web_refusals: a 401 or 403 is set outside the refusal path at %s - a status written here cannot be "
          "attributed to a condition, which is what Q220 closed was" % ", ".join(str(i) for i, _ in literals))
    sys.exit(1)
setter = [i for i, ln in enumerate(lines, 1) if "httpd_resp_set_status" in ln]
if not any(re.search(r"httpd_resp_set_status\(r,\s*status\)", lines[i - 1]) for i in setter):
    print("check_web_refusals: no refusal path sets its status from the argument the wrappers pass")
    sys.exit(1)

# the wrappers, by definition and by the status and counter their single refuse() call carries
wrapper = {}
current = None
for ln in lines:
    d = re.match(r"^static\s+esp_err_t\s+(deny_[a-z_]+)\s*\(", ln)
    if d:
        current = d.group(1)
        wrapper[current] = {"status": None, "counter": None}
        continue
    if current is None:
        continue
    m = re.search(r"return\s+refuse\(r,\s*\"(\d{3})", ln)
    if m:
        wrapper[current]["status"] = m.group(1)
    c = re.search(r"refuse\(r,\s*\"\d{3}[^\"]*\",\s*why,\s*&([a-z_]+)\)", ln)
    if c:
        wrapper[current]["counter"] = c.group(1)
    if re.match(r"^\}", ln):
        current = None

bad = []
for name, w in sorted(wrapper.items()):
    if not w["status"]:
        bad.append("%s sets no status this checker can read - a wrapper it cannot resolve is one it cannot hold"
                   % name)
    if not w["counter"]:
        bad.append("%s does not count in a named counter" % name)
if not wrapper:
    print("check_web_refusals: no refusal wrapper found - nothing was measured")
    sys.exit(1)

# 3. call sites, classified by the condition they stand on - never by default.
sites = {"401": 0, "403": 0, "400": 0}
for i, ln in enumerate(lines, 1):
    m = re.search(r"\b(deny_[a-z_]+)\s*\(\s*r\s*,", ln)
    if not m:
        continue
    name = m.group(1)
    got = wrapper.get(name, {}).get("status")
    if "token_ok(" in ln:
        want, what = "401", "a token that did not match"
    elif "hb_netmgr_xfer_enabled(" in ln or "HB_GATE_ALLOW" in ln:
        want, what = "403", "a token that matched and a thing this device will not do"
    elif '"bad name"' in ln:
        want, what = "400", "a request this server cannot read"
    elif "the code did not match" in ln:
        # The browser's door: a code that did not match is the same class as a token that did not match - the caller's
        # credential is wrong - and it is counted with it, because a guess at a six-character code is the same attack
        # as a guess at the token.
        want, what = "401", "a code that did not match"
    elif "no code in the request" in ln:
        want, what = "400", "a request this server cannot read"
    else:
        bad.append("hb_web.c:%d %s - this checker cannot classify the condition it stands on, so it does not "
                   "guess (Q220 closed)" % (i, ln.strip()))
        continue
    if got != want:
        bad.append("hb_web.c:%d %s answers %s for %s; it must answer %s (Q220 closed)"
                   % (i, name, got or "no status", what, want))
        continue
    sites[want] += 1

# 4. a 403 is behind the token check, in the same handler.
# An unauthenticated caller must never be able to produce a 403: that would make the status an oracle for the
# token - one request telling a guesser their guess was right. Every 403 site is checked to sit after the
# token_ok() line of the handler it is in, which is a reading of the handler's order, and the checker says so.
handler_starts = [i for i, ln in enumerate(lines)
                  if re.match(r"^static\s+esp_err_t\s+[a-z_]+\s*\(\s*httpd_req_t", ln)]
for i, ln in enumerate(lines):
    if not re.search(r"return\s+deny_perm\s*\(", ln):
        continue
    starts = [h for h in handler_starts if h < i]
    if not starts:
        bad.append("hb_web.c:%d a 403 outside any handler this checker can see" % (i + 1))
        continue
    body = "\n".join(lines[starts[-1]:i])
    if "token_ok(" not in body:
        bad.append("hb_web.c:%d answers 403 before the handler has checked the token - that makes the status an "
                   "oracle for the token (Q220 closed)" % (i + 1))

# 5. one counter per status: a shared total cannot answer two questions.
counters = {}
for name, w in wrapper.items():
    if w["counter"]:
        counters.setdefault(w["counter"], set()).add(w["status"])
for c, st in sorted(counters.items()):
    if len(st) > 1:
        bad.append("%s counts %s refusals together - the attack count and the permission count answer different "
                   "questions (Q220 closed)" % (c, " and ".join(sorted(st))))

if sum(sites.values()) == 0:
    print("check_web_refusals: no refusal site found - nothing was measured")
    sys.exit(1)

for b in bad:
    print("check_web_refusals: " + b)
if bad:
    print("check_web_refusals: %d finding(s) over %d refusal site(s)" % (len(bad), sum(sites.values())))
    sys.exit(1)
print("check_web_refusals: %d refusal site(s) - %d answer 401 for a credential that did not match, %d answer 403 after "
      "it matched and behind the token check, %d answer 400 for a request that cannot be read, and each counts in "
      "its own counter"
      % (sum(sites.values()), sites["401"], sites["403"], sites["400"]))
