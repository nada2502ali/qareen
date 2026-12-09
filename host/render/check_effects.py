#!/usr/bin/env python3
"""Item 11: every effect the gate knows about is decided, or declared refused.

Usage: check_effects.py [--src DIR]

Rule 1 of docs/PLAN/ITEM-11-PLAN.md. The effect enum says how many effects this device can perform.
For each member this asks one question: is there a place in the source that asks the gate about it, or
is it in the list of effects the product refuses by decision?

A *decision* call site is `hb_gate_check`, `hb_gate_check_target`, `hb_effect_run_gated` or
`console_write_effect` naming the effect. A call to `hb_effect_record` is the outcome record, not the
decision, and does not count: a record describing an action nothing authorised is the defect this rule
exists to catch (Q41).

The refused list is not a convenience. Each name in it has a reason beside it - a register row that
declares the claim refused, a machine-checked refusal proof, or a register stub - and a name added
without one is a claim about the product that nothing in the tree supports.
"""
import os
import re
import sys

# name -> why the product refuses it rather than deciding it
REFUSED = {
    "RADIO_TX": "C13 SUB-GHZ TRANSMIT is HB_DEC_REFUSED in hb_claims.h",
    "IR_TX": "C15 IR TRANSMIT is HB_DEC_STUB in hb_claims.h",
    "ERASE": "no claim row; refused by the gate's class path, proved by cbmc/gate_per_effect.c P1_ERASE",
    "DEAUTH": "C17 DEAUTH is HB_DEC_REFUSED in hb_claims.h",
    "JAM": "C18 JAMMING is HB_DEC_REFUSED in hb_claims.h",
    "CRED_CAPTURE": "C19 CREDENTIAL CAPTURE is HB_DEC_REFUSED in hb_claims.h",
    "FLOOD": "C22 BEACON FLOOD is HB_DEC_REFUSED in hb_claims.h",
}

# The five ways a decision is asked for in this tree. hb_hal_radio_acquire() is one of them: taking a radio
# is the moment the gate is asked which effect the app is about to perform with it, which is what stops an app
# added later from getting a radio without saying which (Q437/Q447).
DECISION_CALLS = ("hb_gate_check(", "hb_gate_check_target(", "hb_effect_run_gated(", "console_write_effect(",
                  "hb_hal_radio_acquire(")

ENUM_RE = re.compile(r"^\s*(HB_EFFECT_[A-Z0-9_]+)\s*(?:=[^,]*)?,\s*(?://.*)?$")


def enum_members(path):
    with open(path) as f:
        text = f.read()
    # The enum ends at "} hb_effect_t;" and begins at the last "{" before it: the opening line is written
    # differently in different revisions of this header, and a parser that insists on one spelling reported
    # "no members" for a header full of them.
    end = text.index("} hb_effect_t;")
    start = text.rindex("{", 0, end)
    body = text[start:end].splitlines()
    names = []
    for line in body:
        m = ENUM_RE.match(line)
        if m:
            name = m.group(1)
            if name.endswith("__COUNT"):
                continue
            names.append(name[len("HB_EFFECT_"):])
    return names


def sources(src):
    for root, _dirs, files in os.walk(src):
        for fn in files:
            if fn.endswith(".c"):
                yield os.path.join(root, fn)


def decided(src, effect):
    """Return the file:line of a decision call site for this effect, or None."""
    token = "HB_EFFECT_" + effect
    for path in sorted(sources(src)):
        with open(path, errors="replace") as f:
            for n, line in enumerate(f, 1):
                if token not in line:
                    continue
                if line.lstrip().startswith("*"):
                    continue
                if any(c in line for c in DECISION_CALLS):
                    return "%s:%d" % (os.path.relpath(path, src), n)
    return None


def run(root, quiet=False):
    src = os.path.join(root, "components", "qareen", "src")
    header = os.path.join(src, "core", "hb_effect_id.h")
    if not os.path.exists(header):
        print("check_effects: no effect enum at %s" % header)
        return 1
    members = enum_members(header)
    if not members:
        print("check_effects: the enum at %s has no members - an empty set is a failure" % header)
        return 1
    bad = []
    decided_n = 0
    refused_n = 0
    for e in members:
        where = decided(src, e)
        if where:
            decided_n += 1
            continue
        if e in REFUSED:
            refused_n += 1
            continue
        bad.append("HB_EFFECT_%s: no decision call site in the source and not declared refused" % e)
    for b in bad:
        print("check_effects: " + b)
    if bad:
        print("check_effects: %d of %d effect(s) neither decided nor declared refused" % (len(bad), len(members)))
        return 1
    if not quiet:
        print("check_effects: %d effects - %d decided by a call site, %d declared refused by decision"
              % (len(members), decided_n, refused_n))
    return 0


def selftest():
    import tempfile
    import shutil
    cases = []

    def build(members, files, refused):
        d = tempfile.mkdtemp()
        src = os.path.join(d, "components", "qareen", "src", "core")
        os.makedirs(src)
        with open(os.path.join(src, "hb_effect_id.h"), "w") as f:
            f.write("typedef enum {\n")
            for m in members:
                f.write("    HB_EFFECT_%s,   // a comment\n" % m)
            f.write("    HB_EFFECT__COUNT,\n} hb_effect_t;\n")
        for name, body in files.items():
            p = os.path.join(os.path.dirname(src), name)
            with open(p, "w") as f:
                f.write(body)
        return d

    # 1. a decided effect passes
    d = build(["A"], {"app_a.c": "hb_gate_check(HB_EFFECT_A, HB_AUTH_SCOPE_TOKEN);\n"}, {})
    cases.append(("decided", d, 0))
    # 2. an undecided effect fails
    d = build(["A"], {"app_a.c": "int x;\n"}, {})
    cases.append(("undecided", d, 1))
    # 3. an outcome record is not a decision
    d = build(["A"], {"app_a.c": "hb_effect_record(HB_EFFECT_A, 0, \"src\", HB_OK, NULL);\n"}, {})
    cases.append(("record-only", d, 1))
    # 4. a declared-refused effect passes
    d = build(["ERASE"], {"app_a.c": "int x;\n"}, {})
    cases.append(("declared-refused", d, 0))
    # 5. an empty enum fails
    d = build([], {}, {})
    cases.append(("empty-enum", d, 1))

    bad = 0
    for name, d, want in cases:
        got = run(d, quiet=True)
        shutil.rmtree(d, ignore_errors=True)
        if got != want:
            print("check_effects selftest: %s expected %d, got %d" % (name, want, got))
            bad += 1
    if bad:
        print("check_effects selftest: %d of %d case(s) wrong" % (bad, len(cases)))
        return 1
    print("check_effects selftest: %d of %d cases judged as they must be" % (len(cases), len(cases)))
    return 0


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        sys.exit(selftest())
    root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    sys.exit(run(root))
