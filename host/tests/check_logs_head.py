#!/usr/bin/env python3
"""A5: the Logs head is the card's answer, not the switch's position.

The defect: app_logs drew its head from hb_log_persist_enabled(), the setting. With the card full, the file
unopenable, or the volume unmeasurable, the page said PERSIST ON over a log writing nothing - Q275 on the glass
after the log module had learned to tell the difference. hb_log_state_word() existed for this and had no caller
outside the suites.

The instrument is the frame's own record of the text it drew. Two renders: a healthy card, where the head names the
setting, and a card that refuses writes (HB_STORAGE_FAIL=write), where the head must be the reason. The second is
the defect: before the fix the same render drew PERSIST ON.
"""
import json
import os
import pathlib
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
RENDER = HERE.parent / "render" / "render"


def texts(env_extra):
    out = tempfile.mkdtemp(prefix="hb-a5-")
    env = dict(os.environ)
    env["HB_OUT_DIR"] = out
    env["HB_ALLOW_DIRTY"] = "1"
    env.update(env_extra)
    argv = [str(RENDER), "app", "logs"]
    r = subprocess.run(argv, capture_output=True, text=True, timeout=300, env=env)
    if r.returncode != 0:
        raise SystemExit("check_logs_head: %s exited %d: %s" %
                         (" ".join(argv), r.returncode, (r.stderr or r.stdout).strip()[:300]))
    lay = pathlib.Path(out) / "app-logs.layout"
    if not lay.exists():
        raise SystemExit("check_logs_head: %s wrote no layout" % " ".join(argv))
    d = json.loads(lay.read_text(encoding="utf-8"))
    return [t.get("t", "") for t in d.get("texts", []) if isinstance(t, dict)]


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    ok_card = texts({})
    no_file = texts({"HB_STORAGE_FAIL": "write"})

    check("a log that is writing says so in the head", "PERSIST ON" in ok_card, "found %r" % ok_card[5:8])
    check("a card that refuses the file does not say the log is on", "PERSIST ON" not in no_file,
          "found %r" % no_file[5:8])
    check("and the head is the reason instead", "NO FILE" in no_file, "found %r" % no_file[5:8])

    print("check_logs_head: 3 properties read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
