"""QRCK1: the checkpoint the device signs with its own key.

The device signs its head so that a copy of the card is not evidence from another
device. The station countersigns separately, with its own key, in a receipt: the
device's signature is attribution, the station's is standing, and neither replaces
the other.

Layout, little endian:

    0..4    "QRCK1"
    5       version, 1
    6..9    key id, u32          the id the device holds its key under
    10..13  algorithm, u32       1 = RSA-PSS SHA-256, 2 = ECDSA P-256 SHA-256
    14..17  signature length, u32
    18..    signature
    ..      head, 32 bytes       the head these bytes sign

What is signed is the 32-byte head and nothing else. A verifier that holds the head
from the chain state and the device's public key can check it in one step, and a
file whose head disagrees with the chain state is a mismatch between two things the
device wrote, which is a finding on its own.

The tree at head reads a different shape: four bytes of key id followed by the
signature, with no magic and no head (hb_evidence.c:849-862, calling
hb_evidence_head_verify(s_chain.head, sig, siglen, key_id)). That is what this
format replaces, and the station refuses the old shape by name rather than reading
it as a QRCK1 whose magic happens to be missing.
"""
import struct

from . import keys

MAGIC = b"QRCK1"
VERSION = 1
HEADER = 18
HEAD_LEN = 32
ALG_RSA_PSS_SHA256 = 1
ALG_ECDSA_P256_SHA256 = 2
ALG_NAMES = {ALG_RSA_PSS_SHA256: "rsa-pss-sha256",
             ALG_ECDSA_P256_SHA256: "ecdsa-p256-sha256"}


def build(head: bytes, signature: bytes, key_id: int, algorithm: int = ALG_RSA_PSS_SHA256) -> bytes:
    if len(head) != HEAD_LEN:
        raise ValueError("a head is %d bytes, not %d" % (len(head), HEAD_LEN))
    return (MAGIC + struct.pack("<BIII", VERSION, key_id, algorithm, len(signature))
            + signature + head)


def parse(blob: bytes):
    """Return (checkpoint, problems). Offsets are in the message, as the device wrote it."""
    problems = []
    if len(blob) < HEADER + HEAD_LEN:
        return None, ["the checkpoint is %d bytes, shorter than a QRCK1 header and a head"
                      % len(blob)]
    if blob[:5] != MAGIC:
        if len(blob) >= 4 and blob[:4] != MAGIC[:4]:
            key_id = struct.unpack("<I", blob[:4])[0]
            return None, ["bytes 0-4: the checkpoint has no QRCK1 magic. It reads as the "
                          "pre-QRCK1 shape (a 4-byte key id, here %d, then the signature), "
                          "which this reader refuses by name" % key_id]
        return None, ["bytes 0-4: the magic is %r, not %r" % (blob[:5], MAGIC)]
    version, key_id, algorithm, siglen = struct.unpack("<BIII", blob[5:HEADER])
    if version != VERSION:
        problems.append("byte 5 (version): %d; this reader takes %d" % (version, VERSION))
    if algorithm not in ALG_NAMES:
        problems.append("bytes 10-13 (algorithm): %d is not one this reader implements" % algorithm)
    end = HEADER + siglen
    if len(blob) != end + HEAD_LEN:
        problems.append("bytes 14-17 (signature length): %d, which with a %d-byte head does "
                        "not make a %d-byte file" % (siglen, HEAD_LEN, len(blob)))
        return None, problems
    return {
        "version": version,
        "key_id": key_id,
        "algorithm": algorithm,
        "algorithm_name": ALG_NAMES.get(algorithm, str(algorithm)),
        "signature": blob[HEADER:end],
        "head": blob[end:end + HEAD_LEN],
    }, problems


def verify(checkpoint, pub, head: bytes) -> str:
    """Return "" when the signature verifies over this head, or the reason it does not."""
    if checkpoint["head"] != head:
        return ("the checkpoint signs the head %s, the chain state says %s"
                % (checkpoint["head"].hex()[:16], (head or b"").hex()[:16]))
    alg = checkpoint["algorithm"]
    if alg == ALG_RSA_PSS_SHA256:
        return "" if keys.verify_rsa_pss(pub, checkpoint["head"], checkpoint["signature"]) \
            else "the RSA-PSS signature does not verify over this head"
    if alg == ALG_ECDSA_P256_SHA256:
        return "" if keys.verify(pub, checkpoint["head"], checkpoint["signature"]) \
            else "the ECDSA signature does not verify over this head"
    return "algorithm %d is not one this reader implements" % alg
