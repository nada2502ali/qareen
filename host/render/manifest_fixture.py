#!/usr/bin/env python3
"""Write the manifest a scene's harness card holds, and sign it the way the station does.

The harness has a card: hb_hal_storage_root() reads HB_STORAGE_ROOT, and the real
hb_boottrust_card.c reads <root>/manifest.bin and <root>/manifest.sig at boot. This script
produces those two files for a board, in the one encoding hb_manifest_encode() writes, so the
bytes the harness holds are the bytes a device is given. Nothing here decides anything: the
device's own verifier, linked into `make render-crypto`, judges the result.

The signing key is the test-only manifest key committed under host/tests/fixtures/. Its public
half is the one HB_KEY_MANIFEST_DEV_PEM embeds in a host build, so a fixture signed here
verifies through the same path a real manifest does rather than through a host shortcut. The
device build has no such key: hb_keys.h makes HB_KEY_MANIFEST_DEV_PEM an #error there.
"""
import argparse
import hashlib
import os
import struct
import subprocess
import sys

MAGIC = 0x314D4248  # "HBM1"
KEY_ID_MANIFEST_DEV = 1
HERE = os.path.dirname(os.path.abspath(__file__))
KEY = os.path.join(HERE, "..", "tests", "fixtures", "test-only-manifest-signing.key.pem")


def encode(target, version, min_secure, rollback, min_bootloader, image_size, image_hash):
    t = target.encode()
    if not t or len(t) >= 24:
        sys.exit("manifest_fixture: hw_target must be 1..23 bytes")
    out = struct.pack("<7I", MAGIC, version, min_secure, rollback, min_bootloader,
                      KEY_ID_MANIFEST_DEV, image_size)
    out += bytes([len(t)]) + t + image_hash
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--board", required=True, help="the running profile the manifest names")
    ap.add_argument("--out", required=True, help="the directory the harness mounts as its card")
    ap.add_argument("--version", type=int, default=1)
    ap.add_argument("--min-secure-version", type=int, default=0)
    ap.add_argument("--rollback-counter", type=int, default=0)
    ap.add_argument("--min-bootloader", type=int, default=0)
    ap.add_argument("--image-size", type=int, default=0)
    ap.add_argument("--image-hash-of", default=None,
                    help="file whose sha256 goes in the manifest; absent means 32 zero bytes, "
                         "which the boot check does not read (it passes no image digest)")
    a = ap.parse_args()

    if a.image_hash_of:
        with open(a.image_hash_of, "rb") as f:
            h = hashlib.sha256(f.read()).digest()
    else:
        h = b"\0" * 32
    man = encode(a.board, a.version, a.min_secure_version, a.rollback_counter,
                 a.min_bootloader, a.image_size, h)

    os.makedirs(a.out, exist_ok=True)
    mpath = os.path.join(a.out, "manifest.bin")
    spath = os.path.join(a.out, "manifest.sig")
    with open(mpath, "wb") as f:
        f.write(man)
    r = subprocess.run(["openssl", "dgst", "-sha256", "-sign", KEY, "-out", spath, mpath],
                       capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit("manifest_fixture: openssl signing failed: " + r.stderr.strip())
    print(f"{mpath} {len(man)} bytes, {spath} {os.path.getsize(spath)} bytes, board {a.board}")


if __name__ == "__main__":
    main()
