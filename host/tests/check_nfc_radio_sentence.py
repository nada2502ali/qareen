#!/usr/bin/env python3
"""A2: a page that could not take the radio must not describe a poll that went out.

The defect: app_nfc.c set the same state for "the reader answered nothing" and "this app never got the
radio", so opening the NFC page while another app held the radio drew "THE POLL WENT OUT AND NO FRAME
CAME BACK" and "CHECK THE PART ON THE BUS" - sending the person to inspect a part that had not been
spoken to. The holder's name was captured into the row that draws a card's uid and never shown.

The instrument is the render harness: `nfcwords <what> <owner>` drives the app's own code - "failed" runs
the state an acquire failure produces, "mute" the state a silent reader produces - and then asks the page
for the words it would draw. Driving the app rather than setting a number here is the point: a check that
set the state itself would pass on a tree where the acquire failure still chose the reader's state, which
is exactly the defect.

What it cannot see: the layout, and whether a person reads the sentence. It asserts the words.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
# N8: the crypto binary, because the check now drives the app's own poll and the poll takes a gated effect - and since
# Q732 a board that cannot check its own image is refused before the arbiter is reached. A fallback to the plain
# binary would make the check read a refusal about the image and call it a refusal about the holder, which is the
# defect this check exists for, one layer out.
RENDER = HERE.parent / "render" / "render-crypto"
NO_RADIO, MUTE = 6, 3


def provision(board):
    """A device that can check its own image, through the tool the sweep uses: a manifest, its signature from a key the
    harness trusts, and the image its digest names, verified by the real verifier."""
    root = os.path.join(tempfile.mkdtemp(prefix="hb-nfc-"), "store-" + board)
    plan = subprocess.run([sys.executable, str(HERE.parent / "tools" / "manifest_fixture.py"),
                           "--root", root, "--target", board], capture_output=True, text=True)
    # The board the manifest was made for, because the render's own default board is not necessarily the one the
    # fixture names - and a manifest for another board is refused, which reads as "no radio" and not as a fixture error.
    env = {"HB_STORAGE_ROOT": root, "HB_IMAGE_BIN": os.path.join(root, "fixture-image.bin"), "HB_BOARD": board}
    for ln in plan.stdout.splitlines():
        if ln.startswith(("HB_FIXTURE_TRUST_PEM=", "HB_FIXTURE_TRUST_FP=", "HB_FIXTURE_TRUST_ID=")):
            k, v = ln.split("=", 1)
            env[k] = v
    if plan.returncode != 0 or "HB_FIXTURE_TRUST_PEM" not in env:
        return None
    return env


def words(what, owner="", env=None):
    argv = [str(RENDER), "nfcwords", what] + ([owner] if owner else [])
    run_env = dict(os.environ)
    run_env["HB_ALLOW_DIRTY"] = "1"
    if env:
        run_env.update(env)
    try:
        out = subprocess.run(argv, capture_output=True, text=True, timeout=120, env=run_env)
    except OSError as e:
        print("check_nfc_radio_sentence: cannot run %s: %s" % (" ".join(argv), e))
        return None
    if out.returncode != 0:
        print("check_nfc_radio_sentence: %s exited %d: %s" % (" ".join(argv), out.returncode,
                                                              (out.stderr or out.stdout).strip()[:200]))
        return None
    got = {}
    for line in out.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            got[k] = v
    if set(got) != {"word", "line1", "line2"}:
        print("check_nfc_radio_sentence: %s printed %r, not three words" % (" ".join(argv), out.stdout[:200]))
        return None
    return got


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    env = provision("t-embed")
    if env is None:
        print("check_nfc_radio_sentence: the image fixture produced nothing - without it every acquire is refused "
              "for the image and the sentence read would be about the wrong refusal")
        return 1
    radio = words("failed", "defense", env)
    mute = words("mute", env=env)
    # An empty set is not a pass: no words read means the harness or the state number changed.
    if radio is None or mute is None:
        print("check_nfc_radio_sentence: no sentences were read - that is a failure, not a pass")
        return 1

    check("the no-radio state says no poll was sent", radio["word"] == "NO POLL WAS SENT", radio["word"])
    check("its first line says nothing went out",
          "NOTHING WENT OUT" in radio["line1"], radio["line1"])
    check("its second line names the holder", "DEFENSE" in radio["line2"].upper(), radio["line2"])
    for k in ("word", "line1", "line2"):
        check("the no-radio state does not describe a poll that went out (%s)" % k,
              "POLL WENT OUT" not in radio[k].upper(), radio[k])
        check("and does not send the person to the part (%s)" % k,
              "CHECK THE PART" not in radio[k].upper(), radio[k])

    check("the reader that answered nothing still says the poll went out",
          "POLL WENT OUT" in mute["line1"].upper(), mute["line1"])
    check("the two states are two sentences",
          radio["word"] != mute["word"] and radio["line1"] != mute["line1"])

    print("check_nfc_radio_sentence: 2 states read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
