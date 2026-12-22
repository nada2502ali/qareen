#!/usr/bin/env python3
"""A19: a write that failed is not proved by a pin that already sat at the level.

The defect: body_drive discarded the config and write results and set its proof from the read-back alone. A write that
failed on a pin that already sat at the level the press asked for produced a proof that agreed with the request while
nothing was written - the record said the device drove a pin it never drove.

The instrument is the app's own press: `render appcall gpio 4` with a scope token that covers the drive, a pin already
reading the level, and the write failing. What is asserted is the sentence the person reads, which is where the proof
lands on this page - "Driven, but the pin did not read back", never "GPIO 4 driven high".

N8: this used to call hb_app_gpio_test_drive, the body one level below the press, so a regression in the press's own
wiring - running the effect through the gate, then reading what it returned - passed the check that names the drive.
The press runs here, through the gate, with a token minted by the same tool and installed through the same door an
operator's file is: the crypto build, the image fixture, and HB_SCOPE_TOKEN.
"""
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER_CRYPTO = os.path.join(HERE, "..", "render", "render-crypto")
MINT = os.path.join(HERE, "hb-token-mint")
KEY = os.path.join(HERE, "fixtures", "test-only-manifest-signing.key.pem")
BOARD = "safe-s3"
# HB_EFFECT_GPIO_DRIVE is bit 9, so 0x200 covers the drive and nothing else.
GPIO_DRIVE_EFFECTS = "200"


def provision():
    """The image fixture, so the gate gets as far as the token: a gated effect on a board that cannot check its own
    image is refused before the token is read (Q732), and a refusal there would be read as a verdict about the write."""
    root = os.path.join(tempfile.gettempdir(), "hb-gpiodrive-provisioned")
    subprocess.run(["rm", "-rf", root], check=False)
    plan = subprocess.run([sys.executable, os.path.join(HERE, "..", "tools", "manifest_fixture.py"),
                           "--root", root, "--target", BOARD], capture_output=True, text=True)
    prov = {}
    for ln in plan.stdout.splitlines():
        if "=" in ln:
            k, v = ln.split("=", 1)
            prov[k.strip()] = v.strip()
    if not prov:
        raise SystemExit("check_gpio_drive: the image fixture produced nothing: %s%s"
                         % (plan.stdout[-300:], plan.stderr[-300:]))
    return prov


def mint():
    out = tempfile.NamedTemporaryFile(suffix=".tok", delete=False).name
    r = subprocess.run([MINT, KEY, out, GPIO_DRIVE_EFFECTS, "60", "3600"], capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit("check_gpio_drive: the token could not be minted: %s%s" % (r.stdout, r.stderr))
    return out


def press(env_extra, prov):
    tok = mint()
    env = dict(os.environ)
    env.update(prov)
    env.update(env_extra)
    env["HB_SCOPE_TOKEN"] = tok
    try:
        r = subprocess.run([RENDER_CRYPTO, "appcall", "gpio", "4"], capture_output=True, text=True,
                           timeout=120, env=env)
    finally:
        os.unlink(tok)
    if r.returncode != 0:
        raise SystemExit("check_gpio_drive: the press exited %d: %s" % (r.returncode,
                                                                        (r.stderr or r.stdout).strip()[:300]))
    after = [ln for ln in r.stdout.splitlines() if ln.startswith("after|")]
    if not after:
        raise SystemExit("check_gpio_drive: the press printed no after line: %r" % r.stdout[:300])
    out = {}
    for part in after[-1].split("|")[1:]:
        if "=" in part:
            k, v = part.split("=", 1)
            out[k] = v
    return out


def wedge(env_extra):
    """The body's own answer, driven without the gate: what the proof says about a write, not whether the write was
    allowed. This is the instrument for the proof rule; the press above is the instrument for the wiring that uses it."""
    env = dict(os.environ)
    env["HB_ALLOW_DIRTY"] = "1"
    env.update(env_extra)
    r = subprocess.run([RENDER_CRYPTO, "gpiowedge"], capture_output=True, text=True, timeout=120, env=env)
    if r.returncode != 0:
        raise SystemExit("check_gpio_drive: the body probe exited %d: %s" % (r.returncode,
                                                                            (r.stderr or r.stdout).strip()[:300]))
    out = {}
    for ln in r.stdout.splitlines():
        if "=" in ln:
            k, v = ln.split("=", 1)
            out[k.strip()] = v.strip()
    if "proved" not in out:
        raise SystemExit("check_gpio_drive: the body probe printed no proof: %r" % r.stdout[:300])
    return out


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    if not os.path.exists(MINT):
        r = subprocess.run(["make", "--no-print-directory", "-C", HERE, "token-mint"], capture_output=True, text=True)
        if not os.path.exists(MINT):
            raise SystemExit("check_gpio_drive: the token mint tool could not be built: %s%s" % (r.stdout, r.stderr))

    prov = provision()
    # The pin already sits at the level the press asks for, and the write fails: the read-back agrees with the request
    # while nothing was written, which is the state the old proof called proved.
    failed = press({"HB_FREE_PINS": "1", "HB_GPIO_WRITE_FAIL": "1", "HB_GPIO_READ_LEVEL": "1"}, prov)
    worked = press({"HB_FREE_PINS": "1", "HB_GPIO_READ_LEVEL": "1"}, prov)

    check("a failed write is not reported as a drive", failed.get("footer") == "Driven, but the pin did not read back",
          "footer=%r" % failed.get("footer"))
    check("and the press still says the effect ran, so the sentence is about the write and not the gate",
          failed.get("state") == "DRIVEN", "state=%r" % failed.get("state"))
    check("a write that worked, on the same pin, is reported as a drive", worked.get("footer") == "GPIO 4 driven high",
          "footer=%r" % worked.get("footer"))
    check("the two presses are two sentences", failed.get("footer") != worked.get("footer"))

    # The proof itself, one level down, because the press's footer is chosen from the body's result and a proof that
    # disagreed with that result would not move it. Two instruments for two facts: the press for the wiring, the body
    # for what the record says about the write.
    body_failed = wedge({"HB_GPIO_WRITE_FAIL": "1", "HB_GPIO_READ_LEVEL": "1"})
    body_worked = wedge({"HB_GPIO_READ_LEVEL": "1"})
    check("a failed write is not proved, even though the pin already reads the level", body_failed.get("proved") == "0",
          "proved=%s" % body_failed.get("proved"))
    check("and the body answers the write's failure", body_failed.get("result") == "-5",
          "result=%s" % body_failed.get("result"))
    check("a write that worked, on the same pin, is proved", body_worked.get("proved") == "1",
          "proved=%s" % body_worked.get("proved"))

    print("check_gpio_drive: 2 presses and 2 body answers read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
