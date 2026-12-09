#!/usr/bin/env python3
"""Q448 closed: an ungated record is the record of an action the gate never saw, so it cannot claim an
observation. The shape is hb_console.c's detect-reset:

    hb_effect_proof_set(&proof, false, "no-gate", HB_NOGATE_RAM_ONLY);
    hb_effect_record_ungated(...);

proved false, because nothing was read back to prove it, and one of the defined reasons from
hb_effect.h rather than a sentence, because a reader counts these reasons and prose cannot be
counted.

Red on the tree this was written against: screen_lock.c claimed proved true with "the PIN's hash is
in the config and unlocks", which is two things nothing observed - the write returning OK is the
write's report, and nothing proved the device unlocks with that PIN - and the recovery console's
reboot gave a sentence where a reason belongs.

An empty set is not a pass: no call sites found means the parser or the tree changed, not that
every record is honest.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "components" / "qareen"

PROOF = re.compile(
    r"hb_effect_proof_set\s*\(\s*([A-Za-z_&][\w>\-.\[\]]*)\s*,\s*(true|false)\s*,\s*\"([^\"]*)\"\s*,\s*([^;]*?)\)\s*;",
    re.S,
)


def sites():
    for path in sorted(SRC.rglob("*.c")):
        text = path.read_text(encoding="utf-8", errors="replace")
        # The definition is not a call site. Q361 closed changed the return type from void to
        # hb_result_t so the ungated caller can refuse when the record cannot be written, and a
        # lookbehind for "void " alone then read the definition as a site whose proof was
        # whatever proof_set happened to sit above it in the file.
        for m in re.finditer(r"(?<!void )(?<!hb_result_t )hb_effect_record_ungated\s*\(", text):
            # the proof for this record is the last one set before it
            before = text[: m.start()]
            proofs = list(PROOF.finditer(before))
            line = before.count("\n") + 1
            rel = path.relative_to(ROOT)
            if not proofs:
                yield rel, line, None
                continue
            p = proofs[-1]
            yield rel, line, (p.group(1), p.group(2), p.group(3), p.group(4).strip())


def main() -> int:
    found = 0
    bad = []
    for rel, line, proof in sites():
        found += 1
        if proof is None:
            bad.append(f"{rel}:{line} writes an ungated record with no hb_effect_proof_set before it")
            continue
        var, proved, kind, value = proof
        problems = []
        if proved != "false":
            problems.append(f"claims proved:{proved}, and nothing was read back")
        if not value.startswith("HB_NOGATE_"):
            problems.append(f"gives a sentence where a defined reason belongs: {value!r}")
        if kind != "no-gate":
            problems.append(f'kind is "{kind}" rather than "no-gate"')
        if problems:
            bad.append(f"{rel}:{line} ({var}): " + "; ".join(problems))
        else:
            print(f"  {rel}:{line}  proved false, {value}")

    if found == 0:
        print("check_ungated: no ungated record sites found - an empty set is not a pass")
        return 1
    for b in bad:
        print(f"  {b}")
    print(f"check_ungated: {found} ungated record sites, {len(bad)} not stating why they were not gated")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
