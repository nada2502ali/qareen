#!/usr/bin/env python3
"""Q605: every closed row's proof command must reach a script that can fail.

The register is the thing we trust most, and a proof is only a proof if it can come back red. Q604 found the
log-reserve probe printing every verdict and returning 0 whatever it said - two closed rows rested on it. Two is not
the number, so this walks the proof column of docs/AUDIT/closes.tsv, resolves the scripts those commands name, and
flags any whose every exit path is provably zero.

What it reads, and what it refuses to guess:

  * a command's script tokens (.py/.sh) are resolved against the repo root, host/render and host/tests; a command that
    names no script (make, a git command, a bare sentence) is counted as unresolvable, not as a pass - the number is
    printed so the coverage is visible;
  * python: any sys.exit() with a non-zero or non-literal argument, any `raise`, or a main() whose returns are not all
    0 means the script can fail;
  * shell: any explicit `exit` with a non-zero or non-literal status, or a trailing command whose status becomes the
    exit code (anything other than a final `exit 0`), means the same.

What it cannot see, stated rather than implied: it reads exit paths, not behaviour. A script with a reachable `exit 1`
that no input can reach passes here and is a separate question - the plant is still the only proof of that, and rule 15
says the plant goes in the tree.

Usage: check_proofs_can_fail.py [root]
"""
import os
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or Path(__file__).resolve().parents[2]).resolve()
CLOSES = ROOT / "docs/AUDIT/closes.tsv"
TOKEN = re.compile(r"[\w./-]+\.(?:py|sh)\b")


def resolve(tok):
    for base in ("", "host/render", "host/tests"):
        p = (ROOT / base / tok) if base else (ROOT / tok)
        p = Path(os.path.normpath(str(p)))
        if p.is_file():
            return p
    return None


def python_can_fail(text):
    for m in re.finditer(r"sys\.exit\(([^)]*)\)", text):
        arg = m.group(1).strip()
        if arg not in ("0", "None", "False"):
            return True
    if re.search(r"^\s*raise\b", text, re.M):
        return True
    if re.search(r"sys\.exit\(\s*main\(\)", text):
        # main()'s returns decide it: a main that never returns non-zero is an always-green script.
        body = text.split("def main(", 1)[-1]
        returns = re.findall(r"^\s*return\s+([^\n#]+)", body, re.M)
        if any(r.strip() not in ("0", "None", "False") for r in returns):
            return True
    return False


def shell_can_fail(text):
    lines = [l for l in text.splitlines() if l.strip() and not l.strip().startswith("#")]
    if not lines:
        return False
    for m in re.finditer(r"^\s*exit\s+([^\n;]+)", text, re.M):
        arg = m.group(1).strip()
        if arg not in ("0",):
            return True
    last = lines[-1].strip()
    if last == "exit 0":
        return False
    return True  # the last command's status is the exit code


def main():
    if not CLOSES.is_file():
        print("check_proofs_can_fail: FAIL - no %s" % CLOSES)
        return 1
    rows, scripts, unresolvable, flagged = 0, set(), [], []
    for line in CLOSES.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        f = line.split("\t")
        if len(f) < 5 or not f[0].isdigit():
            continue
        rows += 1
        found = [p for p in (resolve(t) for t in TOKEN.findall(f[4])) if p]
        if not found:
            unresolvable.append((f[0], f[4][:60]))
            continue
        for p in found:
            scripts.add(p)
            text = p.read_text(encoding="utf-8", errors="replace")
            can = python_can_fail(text) if p.suffix == ".py" else shell_can_fail(text)
            if not can:
                flagged.append((f[0], str(p.relative_to(ROOT))))
    if flagged:
        for num, path in sorted(set(flagged)):
            print("check_proofs_can_fail: FAIL Q%s is proved by %s, whose every exit path is zero" % (num, path))
        return 1
    print("check_proofs_can_fail: %d closed rows, %d distinct proof scripts, all of them can fail; "
          "%d rows name no script (counted, not passed)" % (rows, len(scripts), len(unresolvable)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
