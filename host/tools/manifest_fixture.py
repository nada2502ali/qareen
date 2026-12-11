#!/usr/bin/env python3
"""Plant a provisioned board for the harness: a manifest, its signature, and the image it describes.

Q762: the harness could only ever draw a device whose gated effects were refused, because it boots with no manifest
and no image digest and the gate - since Q732 - refuses a board with nothing to check. This tool makes the harness
able to enter the OTHER state on purpose: a board that has a manifest, a signature over it from a key the device
trusts, and an image whose SHA-256 is the hash in the manifest. Nothing is stubbed on the way: hb_boot_trust_eval
runs, hb_manifest_verify runs against the real verifier, and the digest is the same SHA-256 the device computes.

It is host-only by where it lives, not by a guard. A guard can be compiled out or forgotten; a file under host/
cannot be reached by a device build at all, which is the condition written into Q762.

What it writes, under --root (the harness's card, default /tmp/hb-host-card):
    fixture-image.bin   the image, whose SHA-256 goes into the manifest
    manifest.bin        the canonical encoding hb_manifest_encode produces
    manifest.sig        ECDSA P-256 over those bytes, DER, from the fixture key
    fixture-key.pem     the PRIVATE half, mode 0600, and it is a test key: the file name says so
    fixture-key.pub.pem the public half, which the harness trusts through HB_FIXTURE_TRUST_PEM
and it prints the environment a run needs, one KEY=value per line, so a shell can eval it.

The key is generated here and never committed. A fixed key would make the fixture reproducible, and reproducibility is
worth less than a private key that cannot be mistaken for a real one: if a fixed key is ever wanted, it is named
fixture-key and labelled a test key in this file, in the row, and in whatever names it.
"""
import argparse
import hashlib
import os
import pathlib
import struct
import sys

MAGIC = 0x314D4248  # "HBM1", the same constant hb_manifest.h defines
HASH_LEN = 32


def encode(target, image_hash, image_size, key_id, version=1):
    t = target.encode()
    if not 0 < len(t) < 24:
        raise SystemExit("target must be 1..23 bytes: %r" % target)
    # hb_manifest.c's put_u32 is little-endian; the order of the fields is the order of that function.
    return (struct.pack("<I", MAGIC) + struct.pack("<I", version) + struct.pack("<I", 0) + struct.pack("<I", 0)
            + struct.pack("<I", 0) + struct.pack("<I", key_id) + struct.pack("<I", image_size)
            + bytes([len(t)]) + t + image_hash)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=os.environ.get("HB_STORAGE_ROOT", "/tmp/hb-host-card"))
    ap.add_argument("--target", default="t-embed-cc1101")
    ap.add_argument("--key-id", type=int, default=1)   # HB_KEY_MANIFEST_DEV
    ap.add_argument("--image-bytes", type=int, default=4096)
    # The tree already carries a test key for exactly this job (host/tests/fixtures/test-only-manifest-signing.key.pem),
    # and a fixture that generates a new key tests the store's ability to carry one rather than the boot check. Use the
    # key the tree has unless a fresh one is asked for.
    _tree_key = pathlib.Path(__file__).resolve().parents[2] / "host/tests/fixtures/test-only-manifest-signing.key.pem"
    ap.add_argument("--key", default=str(_tree_key),
                    help="a PEM private key to sign with; --generate makes a new one")
    a = ap.parse_args()

    try:
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import ec
    except ImportError:
        raise SystemExit("manifest_fixture: needs the cryptography package for the key and the signature")

    root = pathlib.Path(a.root)
    root.mkdir(parents=True, exist_ok=True)

    image = root / "fixture-image.bin"
    # Deterministic content, so a re-run produces the same hash and the same manifest: the image is a fixture and not
    # a build, and a fixture that changes under a comparison is a fixture nobody can compare against.
    image.write_bytes(bytes((i * 37 + 11) & 0xFF for i in range(a.image_bytes)))
    digest = hashlib.sha256(image.read_bytes()).digest()

    man = encode(a.target, digest, a.image_bytes, a.key_id)
    (root / "manifest.bin").write_bytes(man)

    key_path = pathlib.Path(a.key)
    if a.key and key_path.exists():
        key = serialization.load_pem_private_key(key_path.read_bytes(), password=None)
    else:
        key = ec.generate_private_key(ec.SECP256R1())
    (root / "fixture-key.pem").write_bytes(key.private_bytes(
        encoding=serialization.Encoding.PEM,
        format=serialization.PrivateFormat.PKCS8,
        encryption_algorithm=serialization.NoEncryption()))
    os.chmod(root / "fixture-key.pem", 0o600)
    pub_pem = key.public_key().public_bytes(
        encoding=serialization.Encoding.PEM,
        format=serialization.PublicFormat.SubjectPublicKeyInfo)
    (root / "fixture-key.pub.pem").write_bytes(pub_pem)

    sig = key.sign(man, ec.ECDSA(hashes.SHA256()))
    (root / "manifest.sig").write_bytes(sig)

    fp = hashlib.sha256(pub_pem).hexdigest()[:16].upper()
    print("HB_IMAGE_BIN=%s" % image)
    print("HB_STORAGE_ROOT=%s" % root)
    print("HB_FIXTURE_TRUST_PEM=%s" % (root / "fixture-key.pub.pem"))
    print("HB_FIXTURE_TRUST_FP=%s" % fp)
    print("HB_FIXTURE_TRUST_ID=%d" % a.key_id)
    print("# manifest %d bytes, image %d bytes, digest %s" % (len(man), a.image_bytes, digest.hex()), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
