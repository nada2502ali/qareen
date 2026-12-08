#!/usr/bin/env python3
"""The pre-write width measurement must measure the record that is actually written.

Q370: hb_evidence_write measures the metadata with snprintf(NULL, 0, ...) before it creates anything, so an
over-long record is refused before a file exists. That measurement is only worth anything if it formats the same
record the write formats. At a7e2313 it does not: it passes the caller's `filename` where the write passes the
derived `fname`, and 0/0ULL where the write passes the real clock and the monotonic millisecond. The bound is
therefore shorter than the record it bounds, and the authoritative check runs after the artifact is on the card.

What this checker does: it finds every snprintf whose format carries the metadata shape, groups them by that
format, and requires the arguments to match pairwise between the measuring call and the writing call. Destination
arguments (the buffer and its size) are excluded because they are the one pair that must differ. Any pair that
differs must be in ALLOW_ARGS with its reason, and the list may only shrink.

It cannot tell whether the values passed are the widest they can be - only that the two calls pass the same
thing. That is the defect it exists for: the same record measured twice, once to refuse it and once to write it.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", "/tmp/b/a7")
SRC = os.path.join(ROOT, "components/qareen/src")

# (function, position in the argument list, measuring argument, writing argument) -> reason
ALLOW_ARGS = {
    # (file, position in the argument list, measuring argument, writing argument) -> reason it cannot change
    # the width. An entry here is a claim that the two expressions format to the same number of characters.
    ("hb_evidence.c", 2, "sha_placeholder", "sha"):
        "the placeholder is a 64-character literal and the digest is hex(digest,32), also 64 - the "
        "placeholder exists precisely so the width is right before the digest is known",
    ("hb_evidence.c", 8, "hb_time_source_str()", "tsrc"):
        "tsrc is assigned hb_time_source_str() immediately above the write, so the two expressions are the "
        "same call and the same value",
}

MARK = "monotonic_ms"  # the metadata format is the only one that carries this field


def calls(text):
    """[(start, callee, args)] for every snprintf call in the text, args split at top-level commas."""
    out = []
    for m in re.finditer(r"\bsnprintf\s*\(", text):
        i = m.end()
        depth, args, cur = 1, [], ""
        while i < len(text) and depth:
            ch = text[i]
            if ch == '"':                     # a string literal: copy it whole, escapes included
                cur += ch
                i += 1
                while i < len(text):
                    cur += text[i]
                    if text[i] == "\\":
                        i += 1
                        if i < len(text):
                            cur += text[i]
                    elif text[i] == '"':
                        break
                    i += 1
            elif ch in "([{":
                depth += 1
                cur += ch
            elif ch in ")]}":
                depth -= 1
                if depth:
                    cur += ch
            elif ch == "," and depth == 1:
                args.append(cur.strip())
                cur = ""
            else:
                cur += ch
            i += 1
        if cur.strip():
            args.append(cur.strip())
        out.append((m.start(), "snprintf", args))
    return out


def literal(arg):
    """The C string literal in an argument, concatenated, with its escapes kept."""
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', arg)
    return "".join(parts) if parts else None


def main():
    if not os.path.isdir(SRC):
        print("check_record_width: no source at %s" % SRC)
        return 1
    sites = []
    for dirpath, _dirs, files in os.walk(SRC):
        for fn in sorted(files):
            if not fn.endswith(".c"):
                continue
            path = os.path.join(dirpath, fn)
            text = open(path, encoding="utf-8", errors="replace").read()
            for start, _callee, args in calls(text):
                if len(args) < 3:
                    continue
                fmt = literal(args[2] if len(args) > 2 else "")
                if fmt is None or MARK not in fmt:
                    continue
                sites.append({
                    "file": fn, "line": text.count("\n", 0, start) + 1,
                    "fmt": fmt, "rest": args[3:], "dest": args[0],
                })

    if len(sites) < 2:
        print("check_record_width: found %d metadata snprintf calls, expected at least 2 (measure and write)"
              % len(sites))
        return 1

    sites.sort(key=lambda s: s["line"])
    measuring = [s for s in sites if s["dest"].startswith("NULL")]
    writing = [s for s in sites if not s["dest"].startswith("NULL")]
    failures = []
    if not measuring or not writing:
        failures.append("expected one measuring call (NULL buffer) and one writing call, found %d and %d"
                        % (len(measuring), len(writing)))

    for m in measuring:
        w = next((x for x in writing if x["fmt"] == m["fmt"]), None)
        if w is None:
            failures.append("%s:%d the measuring format does not match any writing format - the bound is "
                            "measured against a different record" % (m["file"], m["line"]))
            continue
        if len(m["rest"]) != len(w["rest"]):
            failures.append("%s:%d measuring %d arguments, writing %d"
                            % (m["file"], m["line"], len(m["rest"]), len(w["rest"])))
            continue
        for i, (a, b) in enumerate(zip(m["rest"], w["rest"])):
            a, b = re.sub(r"\s+", "", a), re.sub(r"\s+", "", b)
            if a == b:
                continue
            key = (w["file"], i, a, b)
            if key in ALLOW_ARGS:
                continue
            failures.append("%s:%d argument %d is %r in the measurement and %r in the write - the bound does "
                            "not bound the record" % (m["file"], m["line"], i, a, b))

    for f in failures:
        print("  FAIL " + f)
    print("check_record_width: %d measuring call(s), %d writing call(s), %d allowlisted pair(s), %d failed"
          % (len(measuring), len(writing), len(ALLOW_ARGS), len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
