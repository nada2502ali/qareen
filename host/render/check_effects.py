#!/usr/bin/env python3
"""Item 11: every effect the gate knows about is decided, or declared refused.

Usage: check_effects.py [--src DIR]

Rule 1 of the effect inventory in docs/DECISIONS.md. The effect enum says how many effects this device can perform.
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


# ---------------------------------------------------------------- rule 3
#
# Every call to a function that writes to the world must sit in a function that is passed to
# hb_effect_run_gated() for *that* effect. The table below is the one place the mapping lives: a HAL write
# function with no row fails as unclassified rather than passing, so a function added later cannot slip
# through by not being listed.
HAL_WRITES = {
    "hb_hal_gpio_write": "GPIO_DRIVE",
    "hb_hal_ir_send_nec": "IR_TX",
}

HAL_HEADER_RE = re.compile(r"\bhb_hal_[a-z0-9_]*\b")
# The verb has to be a word of its own: "has_driver" is a query, not a drive, and a naming rule that
# cannot tell them apart reports a read as a write path.
HAL_WRITE_NAME_RE = re.compile(r"hb_hal_[a-z0-9_]*_(write|send|tx|erase|drive)(_[a-z0-9_]+)?$")
FUNC_HDR_RE = re.compile(r"([A-Za-z_]\w*)\s*\([^;{}]*\)\s*$")


def functions_in(text):
    """[(name, first_line, last_line)] for the function definitions in one C file.

    Top-level brace groups only: the scan jumps past each matched pair, so a struct or an initialiser is
    never mistaken for a function. The header of a definition is the text since the last top-level ';' or
    '}', which is what makes a multi-line signature work.
    """
    funcs = []
    i = 0
    header_start = 0
    n = len(text)
    while i < n:
        if text[i] == "{":
            head = text[header_start:i]
            cut = max(head.rfind(";"), head.rfind("}"))
            head = head[cut + 1:].replace("\n", " ")
            m = FUNC_HDR_RE.search(head)
            depth = 0
            j = i
            while j < n:
                if text[j] == "{":
                    depth += 1
                elif text[j] == "}":
                    depth -= 1
                    if depth == 0:
                        break
                j += 1
            if m:
                funcs.append((m.group(1), text.count("\n", 0, i) + 1, text.count("\n", 0, j) + 1))
            i = j + 1
            header_start = i
            continue
        i += 1
    return funcs


def split_args(s):
    out = []
    depth = 0
    cur = ""
    for ch in s:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
            continue
        cur += ch
    out.append(cur)
    return out


def gated_bodies(text):
    """[(body_name, effect_name)] from hb_effect_run_gated(effect, target, authority, source, body, ctx, out).

    Q586 closed: the authority became an argument, so the body moved one place right. Which shape a call is in is read
    from the argument itself - an authority is spelled HB_AUTH_* and nothing else in that position is - rather than
    from the argument count, so a call site that forgot the authority is still parsed as the old shape and fails
    the check that every effect has a decision call site."""
    out = []
    for m in re.finditer(r"hb_effect_run_gated\s*\(\s*HB_EFFECT_([A-Z0-9_]+)\s*,(.*?)\)\s*;", text, re.S):
        args = split_args(m.group(2))
        idx = 3 if len(args) >= 2 and args[1].strip().startswith("HB_AUTH_") else 2
        if len(args) > idx:
            body = args[idx].strip()
            if re.fullmatch(r"[A-Za-z_]\w*", body):
                out.append((body, m.group(1)))
    return out


def enclosing(funcs, line):
    for name, a, b in funcs:
        if a <= line <= b:
            return name
    return None


def hal_unclassified(interfaces):
    """HAL functions whose name says they write to the world, and that have no row in HAL_WRITES."""
    names = set()
    d = interfaces
    if not os.path.isdir(d):
        return []
    for fn in sorted(os.listdir(d)):
        if not fn.endswith(".h"):
            continue
        with open(os.path.join(d, fn), errors="replace") as f:
            for line in f:
                if line.lstrip().startswith("*") or line.lstrip().startswith("/*"):
                    continue
                for m in re.finditer(r"\b(hb_hal_[a-z0-9_]+)\s*\(", line):
                    names.add(m.group(1))
    return sorted(n for n in names if HAL_WRITE_NAME_RE.search(n) and n not in HAL_WRITES)


def rule3(src, interfaces):
    bad = []
    checked = 0
    for name in hal_unclassified(interfaces):
        bad.append("%s() writes to the world by its name and has no effect in HAL_WRITES" % name)
    for path in sorted(sources(src)):
        rel = os.path.relpath(path, src)
        with open(path, errors="replace") as f:
            text = f.read()
        if not any(fn + "(" in text for fn in HAL_WRITES):
            continue
        funcs = functions_in(text)
        bodies = {}
        for body, effect in gated_bodies(text):
            bodies.setdefault(body, set()).add(effect)
        # One level of the call graph, in the direction that matters: a helper called *from* a gated body
        # runs under that body's authority. The first draft walked the other way - what the helper calls -
        # and its own self-test caught it.
        callers = {}
        lines = text.splitlines()
        for fn, a, b in funcs:
            for callee in set(re.findall(r"\b([A-Za-z_]\w*)\s*\(", "\n".join(lines[a - 1:b]))):
                if callee != fn:
                    callers.setdefault(callee, set()).add(fn)
        for hal, effect in sorted(HAL_WRITES.items()):
            for ln, line in enumerate(lines, 1):
                if hal + "(" not in line or line.lstrip().startswith("*"):
                    continue
                enc = enclosing(funcs, ln)
                if not enc:
                    bad.append("%s:%d: %s() is not inside a function this checker can place (unplaced)"
                               % (rel, ln, hal))
                    continue
                checked += 1
                if effect in bodies.get(enc, set()):
                    continue
                if any(effect in bodies.get(c, set()) for c in callers.get(enc, set())):
                    continue
                bad.append("%s:%d: %s() runs in %s(), which is not gated for HB_EFFECT_%s"
                           % (rel, ln, hal, enc, effect))
    return bad, checked


# ---------------------------------------------------------------- rule 4
#
# The half of "no sixth write path" the general rules cannot reach: they are about effects and HAL calls,
# and neither can tell a payload that came from a socket from one the device composed. A file that receives
# bytes on a socket must ask the gate for HB_EFFECT_CARD_WRITE before it opens a file to put them in.
def rule4(src):
    bad = []
    checked = 0
    for path in sorted(sources(src)):
        rel = os.path.relpath(path, src)
        with open(path, errors="replace") as f:
            lines = f.read().splitlines()
        if not any("httpd_req_recv" in l for l in lines):
            continue
        opens = [n for n, l in enumerate(lines, 1)
                 if re.search(r'fopen\([^;]*"[wa]', l) and not l.lstrip().startswith(("*", "/*", "//"))]
        if not opens:
            continue
        checked += 1
        gate = [n for n, l in enumerate(lines, 1)
                if ("hb_gate_check(" in l or "hb_effect_run_gated(" in l)
                and "HB_EFFECT_CARD_WRITE" in l]
        if not gate:
            bad.append("%s: receives on a socket and writes a file, with no gate call for HB_EFFECT_CARD_WRITE"
                       % rel)
        elif gate[0] > opens[0]:
            bad.append("%s:%d: the file is opened before the gate decides (the gate is at line %d)"
                       % (rel, opens[0], gate[0]))
    return bad, checked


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
    interfaces = os.path.join(root, "components", "qareen", "interfaces")
    bad3, checked3 = rule3(src, interfaces)
    for b in bad3:
        print("check_effects: " + b)
    if bad3:
        print("check_effects: %d write path(s) reach the world without the gate for their own effect"
              % len(bad3))
        return 1
    bad4, checked4 = rule4(src)
    for b in bad4:
        print("check_effects: " + b)
    if bad4:
        print("check_effects: %d socket-received write path(s) do not pass the gate first" % len(bad4))
        return 1
    if not quiet:
        print("check_effects: %d effects - %d decided by a call site, %d declared refused by decision"
              % (len(members), decided_n, refused_n))
        print("check_effects: %d world-writing call site(s), every one inside a body gated for its own effect"
              % checked3)
        print("check_effects: %d file(s) that receive on a socket open a file only after the gate"
              % checked4)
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


def selftest4():
    """Rule 4: a socket-received write with the gate first passes, opened first fails, no gate at all fails,
    and a file that receives nothing is not checked."""
    import shutil
    import tempfile

    def tree(cfile):
        d = tempfile.mkdtemp()
        src = os.path.join(d, "components", "qareen", "src", "net")
        os.makedirs(src)
        with open(os.path.join(src, "hb_web.c"), "w") as f:
            f.write(cfile)
        return d

    cases = [
        ("gate-first",
         "if (httpd_req_recv(r, buf, n) < 0) return 0;\n"
         "if (hb_gate_check(HB_EFFECT_CARD_WRITE, HB_AUTH_MANAGEMENT_TOKEN) != HB_GATE_ALLOW) return 0;\n"
         "FILE *f = fopen(p, \"wb\");\n", 0),
        ("opened-first",
         "if (httpd_req_recv(r, buf, n) < 0) return 0;\n"
         "FILE *f = fopen(p, \"wb\");\n"
         "if (hb_gate_check(HB_EFFECT_CARD_WRITE, HB_AUTH_MANAGEMENT_TOKEN) != HB_GATE_ALLOW) return 0;\n", 1),
        ("no-gate",
         "if (httpd_req_recv(r, buf, n) < 0) return 0;\n"
         "FILE *f = fopen(p, \"wb\");\n", 1),
        ("no-socket", "FILE *f = fopen(p, \"wb\");\n", 0),
        # A read-only open is not a write path: the first draft of this rule failed hb_web.c on its
        # "rb" download handler, which is a false red and the reason the mode is part of the test.
        ("read-open",
         "if (httpd_req_recv(r, buf, n) < 0) return 0;\n"
         "FILE *f = fopen(p, \"rb\");\n", 0),
    ]

    bad = 0
    for name, cfile, want in cases:
        d = tree(cfile)
        src = os.path.join(d, "components", "qareen", "src")
        bad4, _n = rule4(src)
        got = 1 if bad4 else 0
        shutil.rmtree(d, ignore_errors=True)
        if got != want:
            print("check_effects selftest: rule 4 %s expected %d, got %d (%s)" % (name, want, got, bad4))
            bad += 1
    if bad:
        print("check_effects selftest: %d of %d rule-4 case(s) wrong" % (bad, len(cases)))
        return 1
    print("check_effects selftest: %d of %d rule-4 cases judged as they must be" % (len(cases), len(cases)))
    return 0


def selftest3():
    """Rule 3's own cases: a gated body passes, the wrong effect fails, no gate fails, one level of
    same-file call passes, and a HAL write function with no table row fails as unclassified."""
    import shutil
    import tempfile

    def tree(decls, cfile):
        d = tempfile.mkdtemp()
        src = os.path.join(d, "components", "qareen", "src")
        iface = os.path.join(d, "components", "qareen", "interfaces")
        os.makedirs(src)
        os.makedirs(iface)
        with open(os.path.join(iface, "hb_hal.h"), "w") as f:
            f.write("hb_result_t hb_hal_gpio_write(int p, int l);\n" + decls)
        with open(os.path.join(src, "app_a.c"), "w") as f:
            f.write(cfile)
        return d

    def body(effect):
        return ("static int body(void) { hb_hal_gpio_write(1, 1); return 0; }\n"
                "void use(void) { hb_gate_decision_t d; "
                "hb_effect_run_gated(HB_EFFECT_%s, 0, HB_AUTH_SCOPE_TOKEN, \"x\", body, NULL, &d); }\n" % effect)

    cases = [
        ("gated-body", tree("", body("GPIO_DRIVE")), 0),
        ("wrong-effect", tree("", body("CONSOLE_WRITE")), 1),
        ("no-gate", tree("", "static int body(void) { hb_hal_gpio_write(1, 1); return 0; }\n"), 1),
        ("one-level", tree("",
                           "static void pin(void) { hb_hal_gpio_write(1, 1); }\n"
                           "static int body(void) { pin(); return 0; }\n"
                           "void use(void) { hb_gate_decision_t d; "
                           "hb_effect_run_gated(HB_EFFECT_GPIO_DRIVE, 0, \"x\", body, NULL, &d); }\n"), 0),
        ("unclassified", tree("hb_result_t hb_hal_flash_write(int a, const void *b, unsigned c);\n",
                               body("GPIO_DRIVE")), 1),
    ]

    bad = 0
    for name, d, want in cases:
        src = os.path.join(d, "components", "qareen", "src")
        iface = os.path.join(d, "components", "qareen", "interfaces")
        bad3, _n = rule3(src, iface)
        got = 1 if bad3 else 0
        shutil.rmtree(d, ignore_errors=True)
        if got != want:
            print("check_effects selftest: rule 3 %s expected %d, got %d (%s)" % (name, want, got, bad3))
            bad += 1
    if bad:
        print("check_effects selftest: %d of %d rule-3 case(s) wrong" % (bad, len(cases)))
        return 1
    print("check_effects selftest: %d of %d rule-3 cases judged as they must be" % (len(cases), len(cases)))
    return 0


if __name__ == "__main__":
    if "--selftest" in sys.argv:
        rc = selftest()
        rc |= selftest3()
        rc |= selftest4()
        sys.exit(1 if rc else 0)
    root = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
    sys.exit(run(root))
