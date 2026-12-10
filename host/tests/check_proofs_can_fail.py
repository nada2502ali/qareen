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


def make_targets_in(cmd):
    """The targets a command line asks make for: skip flags and VAR=value, take the first bare word."""
    out = []
    for m in re.finditer(r"\bmake\b([^\n;|&]*)", cmd):
        bare = [t for t in m.group(1).split() if not t.startswith("-") and "=" not in t and "/" not in t]
        if bare:
            out.append(bare[-1])
    return out
ALWAYS_ZERO = re.compile(r"^\s*(true|:|echo\b|printf\b)")


def makefile_targets(path):
    out, cur = {}, None
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if line.startswith("\t"):
            if cur is not None:
                out[cur].append(line.strip())
        else:
            m = re.match(r"^([A-Za-z0-9_.-]+)\s*:(?!=)", line)
            cur = m.group(1) if m else None
            if cur is not None:
                out.setdefault(cur, [])
    return out


def target_can_fail(name, tables):
    """One more hop: a make target's recipe is a list of commands, and the target can fail iff one of them can."""
    for table in tables:
        if name in table:
            body = [l for l in table[name] if l and not l.startswith("#") and not l.startswith("@echo")]
            if not body:
                return False, "an empty recipe"
            for line in body:
                toks = TOKEN.findall(line)
                resolved = [p for p in (resolve(t) for t in toks) if p]
                if resolved:
                    for p in resolved:
                        text = p.read_text(encoding="utf-8", errors="replace")
                        can = python_can_fail(text) if p.suffix == ".py" else shell_can_fail(text)
                        if can:
                            return True, str(p.relative_to(ROOT))
                    continue
                if ALWAYS_ZERO.match(line):
                    continue
                return True, "a command in the recipe: " + line[:60]
            return False, "every command in the recipe is a print or a no-op"
    return False, "no recipe with that name"


def main():
    if not CLOSES.is_file():
        print("check_proofs_can_fail: FAIL - no %s" % CLOSES)
        return 1
    tables = [makefile_targets(ROOT / "host/render/Makefile"), makefile_targets(ROOT / "host/tests/Makefile")]
    rows, scripts, flagged = 0, set(), []
    by_script = by_target = by_suite = by_command = asserted = 0
    for line in CLOSES.read_text(encoding="utf-8").splitlines():
        if not line or line.startswith("#"):
            continue
        f = line.split("\t")
        if len(f) < 5 or not f[0].isdigit():
            continue
        rows += 1
        found = [p for p in (resolve(t) for t in TOKEN.findall(f[4])) if p]
        if not found:
            # Q605: a proof that names no script is one of three things, and the register has to say which.
            targets = [t for t in make_targets_in(f[4])
                       if t in tables[0] or t in tables[1] or (ROOT / "host/tests" / (t + ".c")).is_file()]
            if targets:
                if (ROOT / "host/tests" / (targets[0] + ".c")).is_file() and targets[0] not in tables[0] \
                        and targets[0] not in tables[1]:
                    by_suite += 1   # a suite the runner builds and runs: it asserts, so it can come back red
                    continue
                can, why = target_can_fail(targets[0], tables)
                if can:
                    by_target += 1
                else:
                    flagged.append((f[0], "make %s (%s)" % (targets[0], why)))
                continue
            if re.search(r"\b(git|grep|sha256sum|ls|wc|awk|sed|diff|python3?|sh)\b", f[4]):
                by_command += 1   # a command that can legitimately fail, or not; counted, not claimed
                continue
            asserted += 1         # a sentence: a claim with no instrument behind it
            continue
        by_script += 1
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
    print("check_proofs_can_fail: %d closed rows: %d proved by a script that can fail (%d distinct), %d by a make "
          "target that resolves to one, %d by a suite the runner builds, %d by another command, %d asserted with no "
          "instrument" % (rows, by_script, len(scripts), by_target, by_suite, by_command, asserted))
    return 0


if __name__ == "__main__":
    sys.exit(main())
