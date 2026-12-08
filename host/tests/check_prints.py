#!/usr/bin/env python3
"""Q262: a debug print must not ship in firmware.

A fprintf(stderr, ...) left in the status bar's shed loop printed on every refresh, on every device, in a
build nobody thought was a debug build. It was found by reading, which is not a gate. This is the gate: the
firmware sources may call printf only from the three files whose job is to print, and anywhere else the call
is a leftover.

The three that print by design:
  core/hb_console.c   the serial console is the product on a headless board
  core/hb_log.c       the logger writes its own file
  core/hb_caps.c      one fatal line when the harness names a board it does not have, before any UI exists
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SCAN = ["components/qareen/src", "components/qareen/interfaces"]
ALLOWED = {
    "components/qareen/src/core/hb_console.c",
    "components/qareen/src/core/hb_log.c",
    "components/qareen/src/core/hb_caps.c",
    # Q262: the evidence writer formats JSON into a FILE* it opened itself. That is writing a record, not
    # telling a human something on a serial port.
    "components/qareen/src/core/hb_evidence.c",
}
CALL = re.compile(r"(?<![A-Za-z0-9_])(printf|fprintf|vprintf|vfprintf|dprintf)\s*\(")

# A print that moved rather than stopped is still a debt, and a green gate that carries a named debt is
# honest where a green gate that does not is the same defect one layer up. Each entry names the call that
# remains, why it is allowed to remain for now, and what is owed. The marker is searched for in the file: a
# debt whose marker is gone has been paid and the entry must go, or the list becomes a place findings retire
# into.
# Q262's first entry left in 693ff84 with the print it named, and the state it owed was not on the glass on
# every panel when it left: the note went to the header band, and the cardputer's thirteen app pages have no
# band. Q286 moves the note to the status strip, which every page carries, so the state is drawn there now.
# What is still missing on that panel is named here instead: the strip has room for the word and the number,
# and nothing on a page with no band says what the number is about. The entry comes back with that wording
# rather than an empty list, because a gate that reports no debt after a fix that leaves a state unqualified
# is the same defect one layer up.
DEBT = [
    {
        "q": "Q262",
        "path": "components/qareen/src/ui/hb_ui.c",
        "marker": "hb_status_bar_note(hb_app_fit_note())",
        "owed": "on a panel with no header band the note stands alone in the strip: 'CUT 266PX' is on the glass "
                "and nothing on that page says what was cut. Naming the subject in the strip (a second slot, "
                "which the 240 px left cluster has and the 170 px one does not) is owed; it is the same panel "
                "budget that leaves those pages with no claim surface at all.",
    },
]


def strip_host_only(text):
    """Drop the regions a device build never compiles.

    A print inside `#ifdef HB_HOST_BUILD` is not shipped - it is the same guard the harness knobs use - so
    the scanner must read the guard rather than the line. Nesting is tracked so one #endif does not close a
    region it did not open.
    """
    out = []
    depth = 0          # nesting depth inside a host-only region; 0 means device code
    host = 0           # depth of the #ifdef that opened the region
    for line in text.splitlines():
        st = line.strip()
        if st.startswith("#ifdef HB_HOST_BUILD") or st.startswith("#if defined(HB_HOST_BUILD)"):
            if depth == 0:
                host = 0
            depth += 1
            out.append("")
            continue
        if st.startswith("#if"):
            if depth:
                depth += 1
            out.append("")
            continue
        if st.startswith("#endif"):
            if depth:
                depth -= 1
            out.append("")
            continue
        out.append("" if depth else line)
    return "\n".join(out)


def strip_comments(text):
    """Comment text is not a call: a rule about prints must not fire on the sentence explaining it."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def main():
    calls = []
    files = 0
    for top in SCAN:
        for base, _dirs, names in os.walk(os.path.join(ROOT, top)):
            for name in sorted(names):
                if not name.endswith((".c", ".h")):
                    continue
                path = os.path.join(base, name)
                rel = os.path.relpath(path, ROOT)
                files += 1
                if rel in ALLOWED:
                    continue
                text = strip_comments(
                    strip_host_only(open(path, encoding="utf-8", errors="replace").read())
                )
                for i, line in enumerate(text.splitlines(), 1):
                    if CALL.search(line):
                        calls.append(f"{rel}:{i}: {line.strip()}")
    for d in DEBT:
        path = os.path.join(ROOT, d["path"])
        text = open(path, encoding="utf-8", errors="replace").read() if os.path.exists(path) else ""
        if d["marker"] not in text:
            print(f"check_prints: debt {d['q']} in {d['path']} is stale - its marker is gone, so the debt was "
                  "paid or the call moved; remove the entry")
            return 1
        line = next((i for i, l in enumerate(text.splitlines(), 1) if d["marker"] in l), 0)
        print(f"check_prints: debt {d['q']} {d['path']}:{line} - {d['owed']}")
    if calls:
        print("check_prints: a print that ships:")
        for c in calls:
            print("  " + c)
        print(f"check_prints: {len(calls)} call(s) outside the three files that print by design")
        return 1
    print(f"check_prints: {files} firmware files, no print outside the three that print by design; "
          f"{len(DEBT)} named debt outstanding"
          + (" (" + ", ".join(d["q"] for d in DEBT) + ")" if DEBT else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
