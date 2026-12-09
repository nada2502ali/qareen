#!/usr/bin/env python3
"""Q331: the names the device writes cannot exist on a FAT volume that has no long file names.

sdkconfig set CONFIG_FATFS_LFN_NONE=y, so every name is 8.3: eight characters, a dot, three. The
writer produces names longer than that by design - an artifact is "<stem>-<16 hex>.json" so that the
name is a fact about the bytes (Q142/Q184) - and a capture is "<name>.qcap". With LFN off, FatFs
mangles those to names like AUTHZ-~1.JSO, and two artifacts that differ only after the eighth
character collide: the second overwrites the first while the chain records both, which is the same
fork Q329 closed was about, arriving by a different road.

So this check reads the names out of the code that writes them, and the file-name policy out of
sdkconfig, and fails when a name the code produces cannot be stored as it is written. It does not
regenerate a document; it compares the two sources of truth.
"""
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
SDKCONFIG = ROOT / "sdkconfig"
DEFAULTS = ROOT / "sdkconfig.defaults"

# (file, the format string the code writes, the longest name it can produce, why)
NAMES = [
    ("components/qareen/src/core/hb_evidence.c", '"%.*s-%.16s.json"', len("x" * 16 + "-" + "0" * 16 + ".json"),
     "an artifact: the caller's stem, its first 16 hex of digest, .json"),
    ("components/qareen/src/core/hb_store.c", '"%s/captures/%s/%s.qcap"', len("x" * 32 + ".qcap"),
     "a capture: its name (1 to 32 bytes, the format's own cap) and .qcap"),
    ("components/qareen/src/core/hb_evidence.c", 'chain.json', len("chain.json"),
     "the chain's high-water state beside the case"),
]


def lfn_enabled(text):
    return bool(re.search(r'^CONFIG_FATFS_LFN_(HEAP|STACK)=y', text, re.M))


def name_fits_8_3(name):
    stem, _, ext = name.rpartition(".")
    return len(stem) <= 8 and len(ext) <= 3 and name.count(".") <= 1


def main():
    bad = 0
    configs = {p: p.read_text() for p in (SDKCONFIG, DEFAULTS) if p.exists()}
    lfn = {p.name: lfn_enabled(t) for p, t in configs.items()}
    none_set = [n for n, t in ((p.name, t) for p, t in configs.items())
                if re.search(r'^CONFIG_FATFS_LFN_NONE=y', t, re.M)]
    for path, needle, longest, why in NAMES:
        src = (ROOT / path).read_text()
        if needle not in src:
            print("check_names: %s no longer contains %s - the name moved, so this check is blind to it"
                  % (path, needle))
            bad += 1
            continue
        sample = "x" * longest
        if name_fits_8_3(sample):
            continue
        # A name longer than 8.3 needs long file names in every configuration that builds the firmware.
        for cfg, has in lfn.items():
            if not has:
                print("check_names: %s can produce a %d-character name (%s) and %s does not enable "
                      "long file names" % (path, longest, why, cfg))
                bad += 1
    if none_set:
        print("check_names: %s sets CONFIG_FATFS_LFN_NONE=y while the writer produces names longer "
              "than 8.3" % ", ".join(none_set))
        bad += 1
    if not bad:
        print("check_names: every name the writer produces fits the file-name policy in sdkconfig")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
