#!/usr/bin/env python3
"""A19: a write that failed is not proved by a pin that already sat at the level.

The defect: body_drive discarded the config and write results and set its proof from the read-back alone. A write that
failed on a pin that already sat at the level the press asked for produced a proof that agreed with the request while
nothing was written - the record said the device drove a pin it never drove.

The instrument is the app's own body, driven through the render harness without the gate (what is measured here is
what the proof says about a write, not whether the write was allowed). Two runs: a pin that already reads the level and
a write that fails - the state the old proof called proved - and the same pin with the write working.
"""
import os
import pathlib
import subprocess
import sys

RENDER = pathlib.Path(__file__).resolve().parent.parent / "render" / "render"


def probe(env_extra):
    env = dict(os.environ)
    env["HB_ALLOW_DIRTY"] = "1"
    env.update(env_extra)
    r = subprocess.run([str(RENDER), "gpiowedge"], capture_output=True, text=True, timeout=120, env=env)
    if r.returncode != 0:
        raise SystemExit("check_gpio_drive: the probe exited %d: %s" % (r.returncode,
                                                                        (r.stderr or r.stdout).strip()[:300]))
    out = {}
    for line in r.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            out[k.strip()] = v.strip()
    if "proved" not in out:
        raise SystemExit("check_gpio_drive: the probe printed no proof: %r" % r.stdout[:300])
    return out


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    failed = probe({"HB_GPIO_WRITE_FAIL": "1", "HB_GPIO_READ_LEVEL": "1"})
    worked = probe({"HB_GPIO_READ_LEVEL": "1"})

    check("a failed write is not proved, even though the pin already reads the level", failed["proved"] == "0",
          "proved=%s" % failed["proved"])
    check("and the body answers the write's failure", failed.get("result") == "-5",
          "result=%s" % failed.get("result"))
    check("a write that worked, on the same pin, is proved", worked["proved"] == "1",
          "proved=%s" % worked["proved"])

    print("check_gpio_drive: 3 properties read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
