#!/usr/bin/env python3
"""The recon press does not count the three candidates as refusals when it had no scope to judge them against.

N4's defect: a press with no confirmed scope judged nothing, and the page counted its three unjudged candidates as
three refusals and said "3 of 3 refused" while the Mission page's out-of-scope count stayed at 0 - one press, two
surfaces, two numbers. It was fixed by making the no-scope branch say what happened ("NO SCOPE - NOT JUDGED") and by
setting the refusal count to zero in that branch. Nothing read the fix afterwards, so the three falses can come back
as a silent regression: put `s_refused = 3;` in that branch, or drop the `s_no_scope` guard from the row, and every
frame still draws, every suite still passes, and the page lies again.

What this reads, and what it would be fooled by (method rule 8). It reads components/qareen/src/apps/app_recon.c as
text and holds four shapes: the no-scope branch sets the count to 0 and nothing else, the judged path counts over the
three candidates through hb_scope_allows(), the row's value prints the not-judged sentence when there was no scope,
and the row's colour is warned on either fact. It cannot see the drawn page: the press runs through LVGL callbacks and
the only frame that would carry the row needs a scene that presses, and a new scene moves the committed frame
baseline. So this is a shape check on the branch that was wrong, not a measurement of the glass - the honest
replacement is a scene that presses the button and a check that reads the EVALUATED row off it, and this file is what
says so until that exists.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT") or os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "components", "qareen", "src", "apps", "app_recon.c")


def main():
    if not os.path.exists(SRC):
        print("check_recon_press: %s is not in this tree (%s) - the press was not read" % ("app_recon.c", SRC))
        return 1
    src = open(SRC, encoding="utf-8", errors="replace").read()
    bad = []

    cb = re.search(r"static void check_cb\(lv_event_t \*e\)\s*\n\{(.*?)\n\}", src, re.S)
    if not cb:
        print("check_recon_press: %s has no check_cb() body, so the press was not read (%s)" % ("app_recon.c", SRC))
        return 1
    body = cb.group(1)

    branch = re.search(r"if \(!hb_scope_confirmed\(\)\) \{(.*?)\n    \}", body, re.S)
    if not branch:
        bad.append("app_recon.c: check_cb() has no `if (!hb_scope_confirmed())` branch, so a press with no scope is "
                   "judged by whatever the code below it does")
    else:
        b = branch.group(1)
        assigns = re.findall(r"s_refused\s*=\s*([^;]+);", b)
        if assigns != ["0"]:
            bad.append("app_recon.c: the no-scope branch sets s_refused to %s; a press with no scope judged nothing "
                       "and the count is 0 (N4 - the three falses were counted as three refusals)"
                       % (", ".join(assigns) if assigns else "nothing"))
        if "s_no_scope = true;" not in b:
            bad.append("app_recon.c: the no-scope branch does not set s_no_scope, so the page cannot tell a press "
                       "that judged nothing from one that refused everything")

    if not re.search(r"for \(int i = 0; i < 3; i\+\+\)\s*if \(!hb_scope_allows\(CAND_IP\[i\]\)\) refused\+\+;", body):
        bad.append("app_recon.c: check_cb() no longer counts the refusals by asking hb_scope_allows() about each of "
                   "the three candidates, so the judged path and the drawn rows are about different questions")
    if "s_refused = refused;" not in body:
        bad.append("app_recon.c: check_cb() does not move the counted refusals into s_refused, so the page's number "
                   "and the press's count are two numbers")

    if 'if (s_no_scope) snprintf(val, sizeof val, "%s", "NO SCOPE - NOT JUDGED");' not in src:
        bad.append("app_recon.c: the EVALUATED row does not print \"NO SCOPE - NOT JUDGED\" when the press had no "
                   "scope, so a press that judged nothing says something else")
    if 'else snprintf(val, sizeof val, "%d of 3 refused", s_refused);' not in src:
        bad.append("app_recon.c: the EVALUATED row does not print the count as \"%d of 3 refused\", so the number the "
                   "page shows is not the one the press counted")
    if "(s_no_scope || s_refused) ? HB_C_WARN : HB_C_OK" not in src:
        bad.append("app_recon.c: the EVALUATED row is not warned on either fact, so a press with no scope draws as "
                   "an ordinary result")

    if bad:
        for b in bad:
            print("check_recon_press: " + b)
        return 1
    print("check_recon_press: app_recon.c's press read: the no-scope branch sets the count to 0 and the not-judged "
          "word, the judged path counts over the three candidates, and the row prints and colours both facts")
    return 0


if __name__ == "__main__":
    sys.exit(main())
