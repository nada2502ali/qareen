#!/usr/bin/env python3
"""Assert what an app's screen says, not what the state variable behind it holds.

The app layer had no host coverage: every render suite was core-level, and on every
board the fake HAL left no claimable pin, so app_gpio built its "no free pin" page and
its Drive and Read callbacks could not be entered at all. That is the cheapest
explanation for Q80 (a refused drive still printed "Level 1") and Q81 (a failed read
printed a level at all - the fake HAL returns -1, so the row read "-1") reaching the tip.

Each case presses one or more option rows through `./render appcall` and reads the frame
back after each press.

Two builds of the harness, on purpose. The plain `render` has no crypto stack, so no
signature verifies and no token installs - that is the product's behaviour on a device
that has never been handed one. `render-crypto` links the real verifier, so a token
minted by host/tools/hb-token-mint installs through the same door an operator's file
takes, and the ALLOW branch of a gated effect can actually be pressed. The granted-drive
cases use it; without it the ALLOW branch of every gated effect would have no coverage at
all, which is how Q80's write-before-the-gate survived.

The granted-drive case is the control that guards the defect, and the end-of-file repeat
is the canonical one: a run where the row never changes makes every "unchanged" case pass
for the wrong reason. Every case here was checked against the defect it guards: put the
Q80 write back before the refusal branch, or the Q81 assignment into the failure branch,
and the case goes red.
"""
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER = os.path.join(HERE, "..", "render", "render")
RENDER_CRYPTO = os.path.join(HERE, "..", "render", "render-crypto")
MINT = os.path.join(HERE, "hb-token-mint")
KEY = os.path.join(HERE, "fixtures", "test-only-manifest-signing.key.pem")

# name, options pressed, env, which build, token (effects-hex, session-cap seconds) or
# None, expected states (one per press), footer prefixes (one per press), expected Level
# row ([before] + one per press, or None), and two presses that must agree.
CASES = [
    # Item 9b: the settings page's two switches answer a refused press with a note row. The note is read from the label
    # the page drew, not from the variable behind it, and the second case presses nothing so the count can be shown to
    # be zero on a page that says nothing - an instrument proved only to count is not proved.
    dict(name="a refused settings toggle draws a note", settings="ap", options=None, env={},
         build="render-crypto", token=None, states=None, footers=["refused: this effect does not accept that authority"],
         levels=None, same=None),
    dict(name="control: no press, no note", settings="none", options=None, env={},
         build="render-crypto", token=None, states=None, footers=[], levels=None, same=None),
    # Item 9b: a refused scan says why, in the footer. The radio is held for the run (HB_HOLD_RADIO, which main() takes
    # for every command), so the real arbiter refuses the acquire and the page's footer carries it. The control presses
    # the same row with the radio free and must NOT say refused.
    dict(name="a refused scan says why in the footer", app="wifi", options="0",
         env={"HB_HOLD_RADIO": "defense:monitor", "HB_FAKE_APS": "1", "HB_APPCALL_SETTLE": "2600"},
         build="render-crypto", token=None,
         states=["RX ONLY"], footers=["refused: the radio is held by defense"], levels=None, same=None),
    # Read while the scan is running, not after it. The harness scan under HB_FAKE_APS completes in under 400 ms
    # (measured 2026-12-16: SCANNING at 100 ms, IDLE at 400 ms), and since 14c14e6 the footer follows the state, so a
    # 2600 ms settle reads the finished page and not the press. The assertion is about the press, so it is made here.
    dict(name="control: the same press with the radio free says nothing of the kind", app="wifi", options="0",
         env={"HB_FAKE_APS": "1", "HB_APPCALL_SETTLE": "100"},
         build="render-crypto", token=None, states=["SCANNING"], footers=["scanning for 3 s"], levels=None, same=None),
    # And the other half of the same press: the scan finishes and the copy follows it back. This is what 14c14e6 was
    # for, and it is the state the 2600 ms settle used to read.
    dict(name="the same press, read after the scan finishes, says the passive line again", app="wifi", options="0",
         env={"HB_FAKE_APS": "1", "HB_APPCALL_SETTLE": "1000"},
         build="render-crypto", token=None, states=["RX ONLY"], footers=["Passive scan. Nothing is transmitted."],
         levels=None, same=None),
    # The subject is "no token, so no drive" - not crypto. It runs on the crypto build because the plain one has no
    # hash to measure an image with, so it refuses a step earlier and the case would read as a token verdict when the
    # device had not got as far as tokens.
    dict(name="a refused drive leaves the level row alone", options="4",
         env={"HB_FREE_PINS": "1"}, build="render-crypto", token=None,
         states=["REFUSED"], footers=["refused: no valid scope token"],
         levels=None, same=("before", 0)),
    dict(name="a failed read leaves the last good level in place", options="5,5",
         env={"HB_FREE_PINS": "1", "HB_GPIO_READ_SEQ": "1,fail"},
         build="render", token=None,
         states=["READ", "FAILED"], footers=["GPIO", "Read failed"],
         levels=None, same=(0, 1)),
    # The control that shows the level row can move at all.
    dict(name="control: a good read does set the level row", options="5",
         env={"HB_FREE_PINS": "1", "HB_GPIO_READ_LEVEL": "1"}, build="render",
         token=None, states=["READ"], footers=["GPIO"], levels=["0", "1"], same=None),
    # The control that guards the defect: a granted drive. HB_EFFECT_GPIO_DRIVE is bit 9,
    # so 0x200 covers it and 0x2 (radio transmit) does not. The first press must move the
    # row 0 to 1 and the second must put it back, so a drive that commits nothing, or one
    # that commits without the gate allowing it, cannot pass.
    dict(name="a granted drive moves the row 0 to 1 and back", options="4,4",
         env={"HB_FREE_PINS": "1"}, build="render-crypto", token=("200", 3600),
         states=["DRIVEN", "DRIVEN"],
         footers=["GPIO 4 driven high", "GPIO 4 driven low"],
         levels=["0", "1", "0"], same=None),
    # The same press with a token that verifies but does not cover this effect: refused,
    # and the row does not move. Without this, the case above would pass on a gate that
    # allows everything a signed token touches.
    # Q725: the Wi-Fi page has to be answerable after a scan. The host's task stub runs the body once, so a
    # scan that has finished says there is nothing to stop and the page goes back to IDLE. Before the fix the
    # page sat in STOPPING for ever and took no input - the state a person reached by pressing Scan and Stop.
    dict(name="a finished scan leaves the Wi-Fi page answerable", app="wifi", options="0,3",
         env={}, build="render", token=None, states=["SCANNING", "IDLE"],
         footers=["scanning for 3 s", "nothing to stop"], levels=None, same=None),
    dict(name="a token that does not cover the drive refuses it", options="4",
         env={"HB_FREE_PINS": "1"}, build="render-crypto", token=("2", 3600),
         states=["REFUSED"], footers=["refused: the token does not cover this action"],
         levels=["0", "0"], same=None),
]


def ensure_mint():
    """Build the mint tool if it is not there.

    The granted cases need it, and the tool is a separate target - so a run of this
    script on its own (which is how the verifier calls it, and how anyone debugging one
    case will call it) has to be able to get it. `make applayer` builds it too; this is
    the same target, not a second build path.
    """
    if os.path.exists(MINT):
        return True
    r = subprocess.run(["make", "--no-print-directory", "-C", HERE, "token-mint"],
                       capture_output=True, text=True)
    if not os.path.exists(MINT):
        print("FAIL the token mint tool is not built and could not be built:\n%s%s"
              % (r.stdout[-800:], r.stderr[-800:]))
        return False
    return True


# The board the app path reports itself as, and so the board the fixture's manifest must name.
BOARD = "safe-s3"


def provision():
    """The precondition every granted case needs: an image this device can verify.

    A drive is refused before the scope-token decision if the device cannot check the image it booted, so on a harness
    with no image every granted case reported a verdict about the token decision it had never reached - seven sentences
    that read as token failures and were the precondition missing. The fixture already exists for the strip-owner gate
    (host/tools/manifest_fixture.py: an ECDSA P-256 test key, a deterministic image, the canonical manifest and its DER
    signature), and main_render.c's seed_trust plants the public key when HB_FIXTURE_TRUST_PEM is set, so the real
    evaluation and the real verify run over bytes the fixture only placed. One fixture, reused, rather than a second one
    that would drift from it.
    """
    root = os.path.join(tempfile.gettempdir(), "hb-applayer-provisioned")
    subprocess.run(["rm", "-rf", root], check=False)
    # The manifest names a board, and the eval refuses one issued for another: the first attempt here minted a t-deck
    # manifest while the app path runs as safe-s3, and the refusal read "the manifest disowns this image" - the right
    # verdict for the wrong reason, and indistinguishable from a digest mismatch until the eval's own why string was
    # printed ("manifest names t-deck, this board is safe-s3"). BOARD is the board the cases drive.
    plan = subprocess.run([sys.executable, os.path.join(HERE, "..", "tools", "manifest_fixture.py"),
                           "--root", root, "--target", BOARD], capture_output=True, text=True)
    prov = {}
    for ln in plan.stdout.splitlines():
        if "=" in ln:
            k, v = ln.split("=", 1)
            prov[k.strip()] = v.strip()
    if not prov:
        print("FAIL the image fixture produced nothing: %s%s" % (plan.stdout[-400:], plan.stderr[-400:]))
    return prov


def mint(spec):
    """Mint a token that verifies on the device's own path. Fails the run if it cannot."""
    effects, cap = spec
    out = tempfile.NamedTemporaryFile(suffix=".tok", delete=False).name
    r = subprocess.run([MINT, KEY, out, effects, "60", str(cap)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print("FAIL cannot mint a token: %s%s" % (r.stdout, r.stderr))
        return None
    return out


PROV = {}


def run(case):
    binary = RENDER_CRYPTO if case["build"] == "render-crypto" else RENDER
    e = dict(os.environ)
    e.update(PROV)
    e.update(case["env"])
    tok = None
    if case["token"]:
        tok = mint(case["token"])
        if not tok:
            return None, "", None
        e["HB_SCOPE_TOKEN"] = tok
    if case.get("settings"):
        argv = [binary, "settingscall", case["settings"]]
    else:
        argv = [binary, "appcall", case.get("app", "gpio"), case["options"]]
    out = subprocess.run(argv, capture_output=True, text=True, env=e)
    raw = out.stdout + out.stderr
    if tok:
        os.unlink(tok)
    if out.returncode != 0:
        return None, raw, None
    if case.get("settings"):
        # One line, read from the page: the note the settings page drew after the press.
        notes = [ln[len("note|"):] for ln in out.stdout.splitlines() if ln.startswith("note|")]
        return (None, notes), raw, None
    before, afters, token_line = None, [], None
    for line in out.stdout.splitlines():
        if line.startswith("before|"):
            before = line
        elif line.startswith("after|"):
            afters.append(line)
        elif line.startswith("token|"):
            token_line = line
    return (before, afters), raw, token_line


def field(line, name):
    m = re.search(r"\|%s=([^|]*)" % re.escape(name), line or "")
    return m.group(1) if m else None


# The sentences the gate says when it could not get as far as the decision a case is about. A case that reaches one of
# these has not tested its subject: it must say so in its own words, not report the precondition's failure as a verdict
# about the token decision (seven sentences did exactly that, and the chain hid them for as long as it did).
PRECONDITION = ("refused: this device could not check the image", "refused: the manifest disowns this image",
                "refused: no manifest on this device")


# Cases that are written, run, and expected to fail - counted and visible, never silent. A case kept as a comment above
# the list is invisible: it does not fail, it does not count, and the next reader sees a green suite and believes it. This
# is the same shape as the gate quarantine in host/tools/gates/run.py: run it, print its line, count it apart, and give
# the row that owns the fix and the condition that takes it out. Empty today: the refused-scan case came out when the
# radio hold it needs was given back to appcall.
QUARANTINE_CASES = {}


def run_quarantined():
    """Run each quarantined case and print what it did. It never adds to the failure count, and it is always printed."""
    for name, (case, why) in QUARANTINE_CASES.items():
        got, raw, _ = run(case)
        ok = False
        if got and got[1]:
            ok = all((field(a, "footer") or "").startswith(case["footers"][i])
                     for i, a in enumerate(got[1]) if i < len(case["footers"]))
        print("%s %s: %s - %s" % ("ok   " if ok else "QUARANTINED", name,
                                  "it passes now, take it out of the quarantine" if ok else why,
                                  "got %r" % ([field(a, "footer") for a in got[1]] if got and got[1] else raw[:200])))
        if ok:
            print("FAIL %s: a quarantined case that passes is a quarantine nobody removed" % name)
            return 1
    return 0


def main():
    global PROV
    failures = checks = 0
    PROV = provision()
    if any(c["token"] for c in CASES) and not ensure_mint():
        return 1
    for case in CASES:
        name = case["name"]
        _precondition_checked = False
        got, raw, token_line = run(case)
        if case["token"]:
            # A token that did not install would make the granted-drive case assert the
            # refusal path and pass for the wrong reason, so the install is checked first.
            checks += 1
            if not (token_line or "").startswith("token|installed"):
                print("FAIL %s: the token did not install (%r)\n%s" % (name, token_line, raw))
                failures += 1
                continue
        if case.get("settings"):
            # The settings cases assert the notes the page drew, one per press, in the order they were read.
            checks += 1
            notes = got[1] if got else []
            want = case["footers"]
            if notes == want:
                print("ok   %s: the page drew %d note(s): %s" % (name, len(notes), notes or "none"))
            else:
                print("FAIL %s: the page drew %r, want %r\n%s" % (name, notes, want, raw))
                failures += 1
            continue
        if not got or not got[0] or len(got[1]) != len(case["states"]):
            print("FAIL %s: the scene did not print one before and %d after lines\n%s"
                  % (name, len(case["states"]), raw))
            failures += 1
            continue
        before, afters = got
        # The precondition, as its own check and before any verdict about the subject: if the gate could not get past
        # the image it is not reporting on the token decision at all.
        for i, a in enumerate(afters):
            foot = (field(a, "footer") or "").lower()
            if any(foot.startswith(pre) for pre in PRECONDITION):
                checks += 1
                print("FAIL %s: precondition not met before press %d - %r. The harness could not present an image this "
                      "device verifies, so this case never reached the %s it is about"
                      % (name, i + 1, field(a, "footer"), "decision" if case["token"] else "behaviour"))
                failures += 1
                _precondition_checked = True
                break
        if _precondition_checked:
            continue
        for i, want in enumerate(case["states"]):
            checks += 1
            if field(afters[i], "state") != want:
                print("FAIL %s: press %d state is %r, want %r"
                      % (name, i + 1, field(afters[i], "state"), want))
                failures += 1
            checks += 1
            # Anchored at the start: a substring match lets "reads" pass on "Read failed",
            # so the assertion would survive a footer that says the opposite.
            want_footer = case["footers"][i]
            if not (field(afters[i], "footer") or "").lower().startswith(want_footer.lower()):
                print("FAIL %s: press %d footer is %r, want it to start with %r"
                      % (name, i + 1, field(afters[i], "footer"), want_footer))
                failures += 1
        if case["levels"]:
            seen = [field(before, "Level")] + [field(a, "Level") for a in afters]
            checks += 1
            if seen != case["levels"]:
                print("FAIL %s: the level row read %r, want %r"
                      % (name, seen, case["levels"]))
                failures += 1
        if case["same"]:
            a, b = case["same"]
            la = field(before, "Level") if a == "before" else field(afters[a], "Level")
            lb = field(afters[b], "Level")
            checks += 1
            if la != lb:
                print("FAIL %s: the level row moved from %r to %r on a path that must"
                      " not move it" % (name, la, lb))
                failures += 1
    # CANONICAL control: the case list above already runs it, and this repeat is the one
    # that carries the weight - a run that never changes the row would make every
    # "unchanged" case pass for the wrong reason. If the two ever disagree, this one wins.
    got, raw, _ = run(dict(name="canonical control", options="5",
                           env={"HB_FREE_PINS": "1", "HB_GPIO_READ_LEVEL": "1"},
                           build="render", token=None, states=["READ"],
                           footers=["GPIO"], levels=None, same=None))
    checks += 1
    if not got or field(got[1][-1], "Level") != "1":
        print("FAIL the control did not reach level 1\n%s" % raw)
        failures += 1
    q_rc = run_quarantined()
    if q_rc:
        failures += 1
    print("applayer: %d cases, %d checks, %d failed, %d quarantined" %
          (len(CASES), checks, failures, len(QUARANTINE_CASES)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
