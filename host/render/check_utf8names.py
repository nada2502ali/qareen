#!/usr/bin/env python3
"""A name the page cannot shorten is not the end of the listing.

Usage: check_utf8names.py <board> <layout>

The Files page measures a name in pixels and shortens it with snprintf's precision, which counts bytes. Every
name on the card is one byte per character in the encoding the device used to select, so a byte count was also
a character count and the two agreed by accident. They stop agreeing the moment the encoding changes, and the
cut then lands inside a character: the label ends in a fragment no font can draw.

There are two things to hold, and only the first is visible on the host:

 - the frame record must be valid UTF-8. A cut inside a character leaves bytes that do not decode, so the
   record itself stops being a JSON file. That is the red this check shows first, and it names the byte.
 - the two configs must select the UTF-8 API encoding. The driver's conversion is what turns a name it cannot
   represent into an empty string, which readdir reports as the end of the directory - every entry behind it
   gone, the listing ended normally, nothing logged. The host renderer lists a real directory through the host
   libc and never goes near FatFs, so it cannot reproduce that path; the config is the part of it a check can
   hold, and this one holds it in both files a build can start from.

The row for a name the face cannot draw carries the entry's type and the number the volume gave it, and the
page carries one line saying why it has no name; the alias itself is not shown, because for a name the
codepage cannot represent the driver's alias is a row of underscores.

The entries behind the Arabic name are asserted too: if the page stopped at that row, the rows created after
it would not be on the frame, and that is the failure a person would see.
"""
import json
import sys

CONFIGS = ("../../sdkconfig", "../../sdkconfig.sim")
BEHIND = ("01-scope", "02-notes", "03-log")


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    board, path = sys.argv[1], sys.argv[2]
    bad = []
    try:
        raw = open(path, "rb").read()
    except OSError as e:
        print("check_utf8names: %s: cannot read %s (%s)" % (board, path, e))
        return 1
    try:
        d = json.loads(raw.decode("utf-8"))
    except UnicodeDecodeError as e:
        print("check_utf8names: %s: the frame record is not valid UTF-8 at byte %d - a name was cut inside a "
              "character" % (board, e.start))
        return 1
    texts = [t.get("t", "") for t in (d.get("texts") or [])]
    arabic = [t for t in texts if any("\u0600" <= c <= "\u06ff" for c in t)]
    if arabic:
        bad.append("a name the face cannot draw is on the frame as raw text (%r) - it would draw as fallback "
                   "boxes" % arabic[0])
    numbered = [t for t in texts if "#" in t and ".TXT" in t.upper()]
    if not numbered:
        bad.append("no row carries the hidden entry's type and number - the row would show nothing")
    if len(numbered) != len({t for t in numbered}):
        bad.append("two hidden rows share a number, so they are the same row")
    # The page has to say why the row has no name, and where it says it depends on the body: a line above the
    # rows when there is room for one and a row still visible under it, and the row's own marker when there is
    # not. Either is the page telling the truth; neither is silence.
    note = "No name: type and size."
    says_why = any(t == note for t in texts) or any(t.startswith("NO NAME ") for t in texts)
    if not says_why:
        bad.append("the page does not say why the row has no name")
    for want in BEHIND:
        if not any(want in t for t in texts):
            bad.append("%s is not on the frame - the listing stopped before it" % want)
    for cfg in CONFIGS:
        try:
            s = open(cfg, encoding="utf-8").read()
        except OSError as e:
            bad.append("%s: cannot read (%s)" % (cfg, e))
            continue
        if "CONFIG_FATFS_API_ENCODING_UTF_8=y" not in s:
            bad.append("%s: the API encoding is not UTF-8" % cfg)
        if "CONFIG_FATFS_API_ENCODING_ANSI_OEM=y" in s:
            bad.append("%s: ANSI/OEM is still the selected encoding" % cfg)
    if bad:
        for b in bad:
            print("FAIL %s: %s" % (board, b))
        return 1
    print("check_utf8names: %s: %d labels, the undrawable name shown as %s with its size, %d entries behind it, "
          "the page says why, both configs UTF-8" % (board, len(texts), numbered[0], len(BEHIND)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
