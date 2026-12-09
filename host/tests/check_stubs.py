#!/usr/bin/env python3
"""Q357: a stub for something that exists is a suite measuring itself.

test_console_gate defined its own hb_detect_reset() and was green for as long as it existed, asserting the
behaviour of a function it defined itself while the real one was free to do anything. That is the same defect as
a source file that is in no image, with the polarity reversed: there, the real code was in nothing; here, the
real code was in the suite's image and the suite used its own copy instead. Both look exactly like a passing
suite.

A stub for something that does NOT exist is a harness - a fake clock, a fake radio - and it is fine. The rule is
narrower: a function defined inside the test tree whose name is also defined by a source in the device build, and
whose defining source is not on that suite's link line, is a suite measuring itself. Every such stub has to be
named in stubs-allowed.txt with the reason it is a harness rather than a copy.

Run from host/render (make stubs), or by hand: python3 ../tests/check_stubs.py
"""
import os
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
TESTS = ROOT / "host/tests"
ALLOWED = TESTS / "stubs-allowed.txt"
CMAKE = ROOT / "components/qareen/CMakeLists.txt"

TYPE_WORDS = ("void", "bool", "int", "unsigned", "size_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t",
              "int8_t", "int16_t", "int32_t", "int64_t", "long", "char", "float", "double", "esp_err_t",
              "hb_result_t", "hb_authority_t", "hb_gate_decision_t", "hb_token_status_t", "hb_clock_t",
              "hb_boot_state_t", "hb_sec_class_t", "const")


def device_sources():
    src = CMAKE.read_text()
    out = []
    for m in re.finditer(r'"((?:src|boards)/[^"]+\.c)"', src):
        out.append(ROOT / "components/qareen" / m.group(1))
    return out


def defined_names(path):
    """Function definitions at column 0 whose line starts with a type word. Bodies, not prototypes."""
    out = set()
    try:
        text = path.read_text(errors="ignore")
    except OSError:
        return out
    for line in text.split("\n"):
        if not line or line[0] in " \t#/*":
            continue
        if line.rstrip().endswith(";"):
            continue
        first = line.split()[0].strip("*")
        if first not in TYPE_WORDS and not first.startswith("hb_"):
            continue
        m = re.match(r"^[A-Za-z_][\w \t\*]*?\b([a-z_][a-z0-9_]*)\s*\(", line)
        if m:
            out.add(m.group(1))
    return out


UNINIT = re.compile(r"\b(?:[A-Za-z_]\w*[\s\*]+)+(\w+)\s*;\s*return\s+\1\s*;")


def uninitialised_returns():
    """Q338 closed: a stub that returns an uninitialised local is undefined behaviour in C and, under a model
    checker, a nondeterministic value the proof never names - which is how the fill proof came to explore tokens no
    verifier can produce. The rule is mechanical: a `T x; return x;` with nothing written to x between them, in a
    file a proof links. Comments are prose about the rule, not the rule."""
    found = []
    for path in sorted((ROOT / "host/tests/cbmc").rglob("*.c")):
            text = path.read_text(errors="replace")
            text = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), text, flags=re.S)
            for n, ln in enumerate(text.splitlines(), 1):
                code = ln.split("//")[0]
                if UNINIT.search(code):
                    found.append("%s:%d returns an uninitialised local - name the nondeterminism with a global, "
                                 "or return a defined value" % (path, n))
    return found


def main():
    dev = {}
    for f in device_sources():
        for name in defined_names(f):
            dev.setdefault(name, f.name)
    if not dev:
        print("check_stubs: no device sources found - the CMake list changed shape")
        return 1

    allowed = {}
    if ALLOWED.exists():
        for line in ALLOWED.read_text().split("\n"):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            head, *clauses = line.split(" || ")
            parts = head.split(None, 2)
            if len(parts) < 3:
                print("check_stubs: malformed line in stubs-allowed.txt: %s" % line)
                return 1
            if len(clauses) != 2 or not clauses[0].startswith("remove: ") or not clauses[1].startswith("blocked: "):
                print("check_stubs: a line needs both clauses - || remove: <what would remove it> || "
                      "blocked: <what it waits on, or permanent>: %s" % line)
                return 1
            allowed[(parts[0], parts[1])] = (parts[2], clauses[0][8:], clauses[1][9:])

    findings = []
    for t in sorted(TESTS.glob("*.c")):
        text = t.read_text(errors="ignore")
        m = re.search(r"^// deps: (.*)$", text, re.M)
        deps = m.group(1) if m else ""
        for name in sorted(defined_names(t) & set(dev)):
            owner = dev[name]
            if owner in deps:
                continue                     # the real definition is on this line: nothing to say
            if (t.name, name) in allowed:
                continue
            findings.append((t.name, name, owner))

    if findings:
        print("check_stubs: a stub for a symbol the device build defines, with the real one not linked:")
        for suite, name, owner in findings:
            print("  %-24s %-30s defined by %s" % (suite, name, owner))
        print("check_stubs: link the real source, or add a line to stubs-allowed.txt:")
        print("check_stubs:   <suite.c> <symbol> <why a harness here is not a copy>")
        return 1

    permanent = sum(1 for v in allowed.values() if v[2] == "permanent")
    uninit = uninitialised_returns()
    if uninit:
        print("check_stubs: %d stub(s) return an uninitialised local:" % len(uninit))
        for u in uninit:
            print("  " + u)
        return 1
    print("check_stubs: every test-local definition of a device symbol is a reasoned harness (%d allowed, "
          "%d permanent, %d with an exit condition)" % (len(allowed), permanent, len(allowed) - permanent))
    return 0


if __name__ == "__main__":
    sys.exit(main())
