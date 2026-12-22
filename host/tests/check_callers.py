#!/usr/bin/env python3
"""A non-static function must have a caller outside the file that defines it.

Three times in one night the right change landed next to the thing instead of on it:
hb_store_sync_dir's only caller was hb_cap_write, which nothing calls, while the two live
rename paths did not sync the directory (Q122); a signature-range sentence was written by
hand beside a guard that had the constant (Q119); a help line promised an image that does
not exist (Q118). The mechanical rule: if a function is not static, something outside its
own file must name it. A helper with no caller is either dead or unfinished, and both are
worth failing on.

Definitions are found by brace depth rather than by regex alone, so a call cannot be
mistaken for a definition. Comments and string literals are stripped first, because a name
in a comment is not a caller.

Exemptions live in callers-exempt.txt with a reason, like excluded.txt: a registration
entry point is called through a table, and that is a fact worth writing down once.
"""
import pathlib, re, sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
SRC_DIRS = [ROOT / "components" / "qareen", ROOT / "main"]
# Q257: the host harness is a caller. hb_app_row_label_src() is called from host/render/main_render.c and
# nowhere in the device tree, so the gate called it an orphan while the harness was the thing that used it.
CALLER_DIRS = [ROOT / "host" / "render"]
EXEMPT = HERE / "callers-exempt.txt"
BASELINE = HERE / "callers-baseline.txt"

CONTROL = {"if", "for", "while", "switch", "return", "sizeof", "else", "do"}


def strip_code(text):
    """Drop comments and string/char literals, keeping line structure."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if c == "/" and i + 1 < n and text[i+1] == "/":
            while i < n and text[i] != "\n":
                i += 1
        elif c == "/" and i + 1 < n and text[i+1] == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i+1] == "/"):
                if text[i] == "\n":
                    out.append("\n")
                i += 1
            i += 2
        elif c in "\"'":
            q = c
            i += 1
            while i < n and text[i] != q:
                if text[i] == "\\":
                    i += 1
                i += 1
            i += 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


DEF_RE = re.compile(r"^\s*(?!static\b)([A-Za-z_][A-Za-z0-9_]*(?:\s+[A-Za-z_][A-Za-z0-9_]*)*"
                    r"[\s\*]+)([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;{}]*)\)\s*$")
# Q257: a definition whose body opens on the signature's own line - "void f(void) { ... }" - never matched
# DEF_RE, which wants the line to end after the parameter list, so hb_strip_overlap() was invisible to the
# gate that exists to find functions with no caller. A definition is a definition however it is laid out.
DEF_ONELINE_RE = re.compile(r"^\s*(?!static\b)([A-Za-z_][A-Za-z0-9_]*(?:\s+[A-Za-z_][A-Za-z0-9_]*)*"
                            r"[\s\*]+)([A-Za-z_][A-Za-z0-9_]*)\s*\(([^;{}]*)\)\s*\{")


def _signatures(code):
    """Join a signature that spans lines into one line, so a definition is matchable.

    The regex matches one line, so "void f(int a,\n       int b)\n{" was invisible to this
    gate - and a gate that only sees what it can enumerate is the defect it was written to
    catch. Join the parameter list before matching, repeatedly, so nested parentheses are
    handled too.
    """
    prev = None
    while prev != code:
        prev = code
        code = re.sub(r"\(([^(){};]*)\n([^(){};]*)\)", r"(\1 \2)", code)
    return code


def spans_in(code):
    """(name, body start, body end) for every definition, in source order, over stripped code.

    Q437's pass-through rule needs to know which function a call sits inside, and a second
    finder written beside this one is the two-places defect the register keeps finding: the
    day the two disagree, one of them is wrong and nothing says which. So the brace walk
    answers both questions - the name list is this list's names - and a call is inside a
    definition when its offset falls between the body's braces.
    """
    found, depth, off, pending, body = [], 0, 0, None, None
    for line in code.splitlines(keepends=True):
        if depth == 0:
            m = DEF_RE.match(line)
            if m and m.group(2) not in CONTROL:
                ret = m.group(1).strip()
                if ret and not ret.startswith(("#", "//")):
                    # the body opens on this line or within the next two non-empty ones, which is
                    # as far as the original line-pair check looked; a declaration ends in ';'
                    pending = m.group(2)
            elif not m:
                one = DEF_ONELINE_RE.match(line)
                if one and one.group(2) not in CONTROL:
                    ret = one.group(1).strip()
                    if ret and not ret.startswith(("#", "//")):
                        pending = one.group(2)
        for i, ch in enumerate(line):
            if ch == "{":
                if depth == 0 and pending:
                    body, name = off + i, pending
                    pending = None
                depth += 1
            elif ch == "}":
                depth = max(0, depth - 1)
                if depth == 0 and body is not None:
                    found.append((name, body, off + i + 1))
                    body = None
        off += len(line)
    return found


def spans(path):
    return spans_in(_signatures(strip_code(path.read_text(errors="replace"))))


def definitions(path):
    return [name for name, _start, _end in spans(path)]


def enclosing(span_list, off):
    for name, start, end in span_list:
        if start <= off < end:
            return name
    return None


def arguments(code, open_paren):
    """The arguments of the call whose '(' is at open_paren, split at top-level commas.

    String literals are already gone (strip_code), so the owner argument reads as empty; that
    is what the Q437 rule below relies on. Returns None when the parentheses do not close.
    """
    depth, i, n = 0, open_paren, len(code)
    parts, start = [], open_paren + 1
    while i < n:
        c = code[i]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                parts.append(code[start:i])
                return parts
        elif c == "," and depth == 1:
            parts.append(code[start:i])
            start = i + 1
        i += 1
    return None


def exempt():
    rows = {}
    if EXEMPT.exists():
        for line in EXEMPT.read_text().splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, sep, why = line.partition("  ")
            if not sep or not why.strip():
                raise SystemExit("callers-exempt.txt: %r has no reason" % line)
            rows[name.strip()] = why.strip()
    return rows


def baseline():
    """Names that had no caller when the gate landed. A ratchet, not an amnesty: the gate
    fails on anything not listed, so a new helper with no caller cannot land, and the list
    only ever shrinks."""
    rows = set()
    if BASELINE.exists():
        for line in BASELINE.read_text().splitlines():
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            rows.add(line.split("  ")[0].strip())
    return rows


def main():
    files = []
    for d in SRC_DIRS:
        files += [p for p in d.rglob("*.c") if "lvgl" not in p.parts]
    texts = {p: strip_code(p.read_text(errors="replace")) for p in files}
    # Q257: callers are searched in the device tree and in the host harness, definitions only in the device
    # tree - the harness is a caller of device code, not a place device helpers are defined.
    callers = dict(texts)
    for d in CALLER_DIRS:
        for p in d.rglob("*.c"):
            callers[p] = strip_code(p.read_text(errors="replace"))
    headers = [p for d in SRC_DIRS for p in d.rglob("*.h") if "lvgl" not in p.parts]
    header_text = "\n".join(p.read_text(errors="replace") for p in headers)
    exc = exempt()

    orphan = []
    total = 0
    for p in files:
        for name in definitions(p):
            total += 1
            if name in exc:
                continue
            word = re.compile(r"\b%s\b" % re.escape(name))
            named_elsewhere = any(word.search(t) for q, t in callers.items() if q != p)
            in_header = bool(word.search(header_text)) and name not in definitions(p)
            if not named_elsewhere:
                orphan.append((p.relative_to(ROOT), name, in_header))

    base = baseline()
    # Q190 closed: the baseline is a list of accepted debts and it only shrinks. An entry whose
    # function has a caller is a stale debt: the pass/fail is right and the number is wrong,
    # and that number is the list we keep mining for missing setters.
    now_called = sorted(n for n in base if n not in {o[1] for o in orphan})
    fresh = [o for o in orphan if o[1] not in base]
    # Q257: this used to return on the prune branch, so a run that had a stale entry to prune never built
    # the fresh list - the gate hid its own other half. Both lists come out of one run.
    if now_called:
        print("check_callers: baseline entries that now have a caller (or no longer exist):")
        for name in now_called:
            print("  %s" % name)
        print("check_callers: prune them - the baseline may only shrink")
    if fresh:
        print("check_callers: non-static functions with no caller outside their own file:")
        for rel, name, in_header in fresh:
            print("  %s: %s%s" % (rel, name, " (declared in a header, still uncalled)" if in_header else ""))
        print("check_callers: %d new of %d definitions; %d more are on the baseline"
              % (len(fresh), total, len(orphan) - len(fresh)))
    # Q437: the radio is taken for an effect, and the gate decides at acquisition. The defect this rule
    # exists for: five transmitting sites held the radio and submitted nothing, because the gate lived in
    # each app and a new app could forget it. So every acquire in the device tree names an effect literal -
    # a variable would let the record say nothing about what was about to happen - and the five passive
    # sites are named here rather than counted, so deleting one is a failure instead of a smaller number.
    # The owner argument is a string literal, and strip_code() removes those, so the first argument is empty
    # in the text this matches. That is why the first group is [^,]* rather than [^,]+.
    CALL = re.compile(r"hb_hal_radio_acquire\s*\(\s*[^,]*,\s*[^,]+,\s*([A-Za-z_0-9]+)")
    NAMED = ["app_ble.c", "app_nfc.c", "app_wifi.c", "app_defense.c", "app_csi.c"]
    # Q437, one level down: the arbiter's own Wi-Fi entry point forwards the effect its caller named, because
    # it serves two of them - a join and an access point - and a literal chosen inside the wrapper would have
    # to be wrong for one, so the record would say "access point" for a join. That is the defect Q437 exists
    # for, so the wrapper may forward, on two conditions: it is named here with its reason, and every caller of
    # it names the literal. Two directions, the shape NAMED has: a variable passed to a wrapper that is not in
    # this table fails, and an entry that no longer forwards a parameter is a stale line and fails too.
    # The number is the effect's position in the wrapper's signature, counting from one, so the rule reads the
    # argument the wrapper actually forwards rather than one that happens to sit in the same place.
    PASS_THROUGH = {
        "hb_hal_radio_wifi_mode": (2, "serves a join (HB_EFFECT_WIFI_JOIN) and an access point "
                                     "(HB_EFFECT_WIFI_AP), so it forwards the caller's effect; a literal here "
                                     "would be wrong for one of them"),
    }
    unnamed, acquirers, acquire_calls, forwarding = [], set(), 0, set()
    for src, t in texts.items():
        code = _signatures(t)
        sp = spans_in(code)
        for m in CALL.finditer(code):
            if m.group(1) == "hb_effect_t":   # the definition in hb_radio.c, not a call
                continue
            acquire_calls += 1
            acquirers.add(src.name)
            if m.group(1).startswith("HB_EFFECT_"):
                continue
            holder = enclosing(sp, m.start())
            if holder in PASS_THROUGH:
                forwarding.add(holder)
                continue
            unnamed.append((src.relative_to(ROOT), m.group(1), holder))
    missing = [n for n in NAMED if n not in acquirers]
    # The other half: the wrapper's own callers must name the literal, or the effect is unnamed one level up
    # and this rule has only moved the silence.
    forward_calls = []
    for wrapper, (pos, _why) in PASS_THROUGH.items():
        pat = re.compile(r"\b%s\s*\(" % re.escape(wrapper))
        for src, t in texts.items():
            code = _signatures(t)
            for m in pat.finditer(code):
                args = arguments(code, code.index("(", m.end() - 1))
                if args is None or len(args) < pos:
                    continue
                arg = args[pos - 1].strip()
                if re.search(r"\bhb_effect_t\b", arg):   # the definition, not a call
                    continue
                if not re.match(r"HB_EFFECT_[A-Z0-9_]+$", arg):
                    forward_calls.append((src.relative_to(ROOT), wrapper, arg))
    stale = [w for w in PASS_THROUGH if w not in forwarding]
    if unnamed or missing or forward_calls or stale:
        for rel, arg, holder in unnamed:
            print("check_callers: %s takes the radio for %s, which names no effect%s"
                  % (rel, arg, "" if holder is None else
                     " (inside %s, which is not in PASS_THROUGH)" % holder))
        for rel, wrapper, arg in forward_calls:
            print("check_callers: %s calls %s with %s, which names no effect - a wrapper may forward the "
                  "effect it was given only if its callers name the literal" % (rel, wrapper, arg))
        for n in missing:
            print("check_callers: %s no longer takes the radio - if it stopped, remove it from NAMED; "
                  "if it moved, the gate went with it" % n)
        for w in stale:
            print("check_callers: %s is in PASS_THROUGH and no longer forwards an effect - if it names its "
                  "own, remove the entry; if it stopped taking the radio, the wrapper went with it" % w)
        print("check_callers: the acquisition gate is named by the five sites, not by a count")
        return 1

    if now_called or fresh:
        return 1

    print("check_callers: %d non-static definitions, %d on the baseline, none new; %d acquire sites name an "
          "effect, %d wrapper forwards one its callers named"
          % (total, len(orphan), acquire_calls, len(forwarding)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
