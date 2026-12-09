#!/usr/bin/env python3
"""No state change without a record.

The rule the tree holds from this commit: an action that changes persistent state either goes through
the gate, or it is recorded ungated with a fixed reason that says why no scope applies. Nothing is
silent. `detect reset` follows it, setting the PIN from the lock screen now follows it, and this check
is what makes the next one follow it too.

It reads the source rather than a document: for every call to one of the state-changing functions
below, it finds the function the call sits in and asks whether that function reaches a record path -
the gate (hb_effect_run_gated / console_write) or an ungated record (hb_effect_record_ungated).
"""
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SRC = ROOT / "components/qareen/src"
BASELINE = pathlib.Path(__file__).resolve().parent / "records-baseline.txt"

STATE_CALLS = [
    ("hb_lock_set(", "sets the device PIN"),
    ("hb_lock_clear(", "clears the device PIN"),
    ("hb_detect_baseline_add(", "changes what the device will alert on"),
    ("hb_detect_reset(", "erases the detection tables and the baseline"),
    ("hb_perm_grant(", "grants a capability bit"),
]

RECORD_PATHS = ("hb_effect_run_gated(", "hb_effect_record_ungated(", "hb_effect_record(",
                "console_write(", "console_write_effect(",
                # Q532 closed: a record of its own through the evidence writer is a record path. The scope's lifecycle
                # reaches one now (D136), and a checker that does not know the writer is a path would have called
                # that fix a silence.
                "hb_evidence_write(")


def function_name(line):
    m = re.match(r"^(?:static\s+)?[A-Za-z_][\w \t\*]*?\b([a-z_][\w]*)\s*\(", line)
    return m.group(1) if m else ""


def enclosing_function(lines, at):
    for i in range(at, -1, -1):
        if re.match(r"^[A-Za-z_][\w \t\*]*\([^;]*$", lines[i].rstrip()):
            j = i
            while j < len(lines) and "{" not in lines[j]:
                j += 1
            depth = 0
            for k in range(j, len(lines)):
                depth += lines[k].count("{") - lines[k].count("}")
                if depth == 0 and k > j:
                    return i, k
            return i, len(lines) - 1
    return 0, len(lines) - 1


def scope_lifecycle():
    """The scope's lifecycle sites, counted from hb_scope.c by the checker that holds their records.

    Q532 closed: this file used to name two of the three sites by hand and report "4 state-changing calls, every one
    reaches a record path" while check_scope_record reported the opposite. The count now comes from the module that
    owns the question, so the two cannot answer differently; a scope call site outside that list is not this
    checker's business, because the scope records its own transitions and the caller records its action."""
    import importlib.util
    here = pathlib.Path(__file__).resolve().parent
    spec = importlib.util.spec_from_file_location("check_scope_record", here / "check_scope_record.py")
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    src = ROOT / "components/qareen/src/core/hb_scope.c"
    return mod.lifecycle_sites(src.read_text(encoding="utf-8"))


def main():
    known = {}
    if BASELINE.exists():
        for line in BASELINE.read_text().splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            key, _, why = line.partition("  ")
            known[key.strip()] = why.strip()
    bad, checked, recorded = [], 0, 0
    for path in sorted(SRC.rglob("*.c")):
        text = path.read_text()
        lines = text.splitlines()
        for call, why in STATE_CALLS:
            for m in re.finditer(re.escape(call), text):
                at = text.count("\n", 0, m.start())
                start, end = enclosing_function(lines, at)
                body = "\n".join(lines[start:end + 1])
                fname = function_name(lines[start])
                # A definition is not a call, a console effect body is called by console_write_effect()
                # in the function that owns the record, and a thin wrapper in the same module delegates
                # to the function that does the work.
                # Q337: a gated effect's body is called by the gate, and the record is the gate's.
                # The signature is the marker: a function that takes hb_effect_proof_t *proof is a
                # body callback, so the call inside it is recorded one level up. Without this the
                # check was red on a correct tree (hb_baseline_body), which is why nothing ran it.
                header = "\n".join(lines[max(0, start - 2):start + 3])
                if fname and (fname == call.rstrip("(") or fname.startswith("body_")
                              or call.rstrip("(").startswith(fname)
                              or call.rstrip("(") in fname
                              or "hb_effect_proof_t" in header):
                    continue
                checked += 1
                if any(r in body for r in RECORD_PATHS):
                    continue
                rel = str(path.relative_to(ROOT))
                key = "%s %s" % (rel, call.rstrip("("))
                if key in known:
                    recorded += 1
                    continue
                bad.append("%s:%d %s (%s) - the function it is in reaches no record path"
                           % (rel, at + 1, call.rstrip("("), why))
    for b in bad:
        print("check_records: " + b)
    if bad:
        print("check_records: %d of %d state-changing calls are silent" % (len(bad), checked))
        return 1
    if checked == 0:
        print("check_records: no state-changing call under %s - an empty set is not a pass (Q499)" % ROOT)
        return 1
    life = scope_lifecycle()
    if not life:
        print("check_records: the scope's lifecycle sites could not be counted - hb_scope.c assigns no active "
              "state, so either the module moved or this check is blind")
        return 1
    print("check_records: %d state-changing calls, every one reaches a record path (%d recorded "
          "with a reason in records-baseline.txt); the scope's %d lifecycle sites (%s) are held by "
          "check_scope_record, which is in the gate beside this one"
          % (checked, recorded, len(life), ", ".join(life)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
