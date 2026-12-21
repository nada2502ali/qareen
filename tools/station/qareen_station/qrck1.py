"""QRCK version 1: the checkpoint the station writes and the device reads.

The format is the firmware's, defined in `components/qareen/src/core/hb_ckpt.h` and
argued in `docs/PLAN/ITEM-5B-FORMAT.md`. It is not the station's to choose: the
station writes this file and the device parses it, so the parser that decides
whether the two ends agree is `hb_ckpt_parse`, and `tests/ckpt_xcheck.c` compiles
that parser from the tree and runs it over what this module writes.

Layout, little endian:

    0   magic             4   "QRCK"
    4   version           1   1
    5   key id            4   the id of the key the station signed with
    9   algorithm         1   1 = RSA-3072 with SHA-256
    10  signature length  2   384 for algorithm 1
    12  head             32   SHA-256 of the chain head
    44  signature         n   the station's signature over bytes 0..43

The signature covers bytes 0 through 43 inclusive: magic, version, key id,
algorithm, signature length and head. It does not cover the signature field, which
is what lets the signed region be defined without it.

This module used to write a different layout - a five-byte magic, a u32 algorithm,
a u32 signature length and the signature over the head alone - and the two ends
could not read each other at all. The review measured it: the device's parser called
the station's file version 49. Nothing here is compatible with that layout, on
purpose, and the old shape is refused by name rather than guessed at.
"""
import struct

from . import keys

MAGIC = b"QRCK"
VERSION = 1
ALG_RSA3072_SHA256 = 1
ALG1_SIG_LEN = 384
HEAD_LEN = 32

OFF_MAGIC = 0
OFF_VERSION = 4
OFF_KEY_ID = 5
OFF_ALG = 9
OFF_SIGLEN = 10
OFF_HEAD = 12
OFF_SIG = 44
SIGNED_LEN = OFF_SIG

ALG_NAMES = {ALG_RSA3072_SHA256: "rsa3072-sha256"}


def build(head: bytes, key, key_id: int, algorithm: int = ALG_RSA3072_SHA256) -> bytes:
    """Write a checkpoint the device can parse. key is the station's checkpoint key."""
    if len(head) != HEAD_LEN:
        raise ValueError("a head is %d bytes, not %d" % (len(head), HEAD_LEN))
    if algorithm != ALG_RSA3072_SHA256:
        raise ValueError("algorithm %d is not one this build has" % algorithm)
    signed = (MAGIC + bytes([VERSION]) + struct.pack("<I", key_id) + bytes([algorithm])
              + struct.pack("<H", ALG1_SIG_LEN) + head)
    return signed + keys.sign_rsa_pss(key, signed)


def parse(blob: bytes):
    """Return (checkpoint, problems). The verdict names are hb_ckpt.h's, not new ones."""
    problems = []
    if blob is None:
        return None, ["absent: no checkpoint was handed over to read"]
    if len(blob) < 4:
        return None, ["truncated: the checkpoint carries %d byte(s), too few to hold a magic" % len(blob)]
    if blob[:4] != MAGIC:
        if len(blob) <= 4:
            return None, ["truncated: %d byte(s), neither shape" % len(blob)]
        return None, ["old_shape: bytes 0-3 are %r, so this is the older shape - four bytes of key "
                      "id followed by a signature, with no magic and no head" % blob[:4]]
    if len(blob) < OFF_KEY_ID:
        return None, ["truncated: the checkpoint says QRCK and carries %d byte(s), too few to hold "
                      "a version" % len(blob)]
    version = blob[OFF_VERSION]
    if version != VERSION:
        return None, ["bad_version: byte 4 is %d, and this build reads version %d"
                      % (version, VERSION)]
    if len(blob) < OFF_HEAD:
        return None, ["truncated: version 1 and %d byte(s), too few to hold the key id, algorithm, "
                      "signature length and head" % len(blob)]
    key_id = struct.unpack("<I", blob[OFF_KEY_ID:OFF_ALG])[0]
    algorithm = blob[OFF_ALG]
    sig_len = struct.unpack("<H", blob[OFF_SIGLEN:OFF_HEAD])[0]
    if algorithm != ALG_RSA3072_SHA256:
        return None, ["bad_algorithm: byte 9 is %d, and this build has only %d (RSA-3072 with SHA-256)"
                      % (algorithm, ALG_RSA3072_SHA256)]
    if sig_len != ALG1_SIG_LEN:
        return None, ["bad_length: bytes 10-11 say %d, and algorithm %d implies %d"
                      % (sig_len, algorithm, ALG1_SIG_LEN)]
    total = OFF_SIG + sig_len
    if len(blob) < total:
        return None, ["truncated: the checkpoint declares %d bytes and carries %d" % (total, len(blob))]
    if len(blob) > total:
        return None, ["too_long: the checkpoint declares %d bytes and carries %d, so there is more "
                      "after it" % (total, len(blob))]
    return {
        "verdict": "ok",
        "version": version,
        "key_id": key_id,
        "algorithm": algorithm,
        "algorithm_name": ALG_NAMES.get(algorithm, str(algorithm)),
        "sig_len": sig_len,
        "head": blob[OFF_HEAD:OFF_SIG],
        "signature": blob[OFF_SIG:total],
        "signed": blob[:SIGNED_LEN],
        "total": total,
    }, problems


def verify(checkpoint, pub, head: bytes = None) -> str:
    """Return "" when the signature verifies over the signed region, or the reason it does not."""
    if head is not None and checkpoint["head"] != head:
        return ("the checkpoint signs the head %s, the chain state says %s"
                % (checkpoint["head"].hex()[:16], (head or b"").hex()[:16]))
    if not keys.verify_rsa_pss(pub, checkpoint["signed"], checkpoint["signature"]):
        return "the RSA-PSS signature does not verify over bytes 0..%d" % (SIGNED_LEN - 1)
    return ""
