"""A case receipt: what the station countersigns, and how it is checked.

The receipt is the station's statement that it saw this case at this length with
this head. It is not the device's signature: the device signs its own checkpoint
with a key it holds (QRCK1), and the two say different things. The device says
which device wrote these records. The station says how many records the station
has seen from that device, which is the only thing that catches a case rolled back
to an older state that is consistent and signed.

A receipt is a JSON object holding the exact signed bytes (base64) beside the
parsed message, so a verifier checks the bytes it was given and then checks that
those bytes are the canonical encoding of the message beside them. A receipt that
was edited in transit fails the first, and one that was re-encoded fails the
second.
"""
import base64
import datetime
import json

from . import keys
from .canon import canon

KIND = "qareen-case-receipt"
VERSION = 1


def build_message(case, rep, station_fp, device, taken_unix, case_digest, verdict, strict=False):
    return {
        "v": VERSION,
        "kind": KIND,
        "station": station_fp,
        "device": device or None,
        "case": case.case_id,
        "count": (case.chain_state or {}).get("count"),
        "head": (case.chain_state or {}).get("head"),
        "genesis": getattr(case, "_genesis", None),
        "case_digest": case_digest,
        "taken_at": datetime.datetime.fromtimestamp(taken_unix, datetime.timezone.utc)
                    .strftime("%Y-%m-%dT%H:%M:%SZ"),
        "taken_unix": int(taken_unix),
        "verdict": verdict,
        "strict": bool(strict),
        "ran": sorted(c.id for c in rep.checks if c.status not in ("skip", "warn")),
        "warned": sorted(c.id for c in rep.checks if c.status == "warn"),
        "not_run": sorted(c.id for c in rep.checks if c.status == "skip"),
    }


def sign(key, message) -> dict:
    body = canon(message)
    return {
        "alg": keys.ALG,
        "key_fingerprint": message["station"],
        "message": message,
        "message_b64": base64.b64encode(body).decode("ascii"),
        "sig_b64": base64.b64encode(keys.sign(key, body)).decode("ascii"),
    }


def verify(receipt, pub) -> str:
    """Return "" when the receipt is good, or the reason it is not."""
    if not isinstance(receipt, dict):
        return "the receipt is not an object"
    if receipt.get("alg") != keys.ALG:
        return "unknown algorithm %r" % (receipt.get("alg"),)
    try:
        body = base64.b64decode(receipt["message_b64"], validate=True)
        sig = base64.b64decode(receipt["sig_b64"], validate=True)
    except (KeyError, ValueError):
        return "the receipt has no readable message or signature"
    message = receipt.get("message")
    if not isinstance(message, dict):
        return "the receipt has no parsed message"
    if canon(message) != body:
        return "the message beside the signature is not the message that was signed"
    if message.get("kind") != KIND or message.get("v") != VERSION:
        return "not a version %d %s" % (VERSION, KIND)
    if keys.fingerprint(pub) != receipt.get("key_fingerprint"):
        return "signed by a key other than the one supplied"
    if not keys.verify(pub, body, sig):
        return "the signature does not verify over these bytes"
    return ""


def load(path):
    with open(path, "rb") as f:
        return json.loads(f.read().decode("utf-8"))
