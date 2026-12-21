"""Device identity: the provisioning record, the device certificate, and revocation.

Three signed objects, all with the same envelope as a receipt (canonical JSON bytes,
ECDSA P-256, the bytes kept beside the parsed message), because a verifier that can
check one can check all three and there is one place to get the encoding wrong.

A provisioning record is the station's note that it performed a ceremony with a
unit: it holds the label the device reported, the key the device proved it holds,
the challenge the station chose and the signature the device returned over it, and
the hash of what the device read back from its own key block. A record without a
verified challenge signature is not a provisioning, it is a claim, and it is never
written.

A device certificate is the binding a verifier holds: this label, this public key,
this key id, this algorithm. It is what turns the label from a string into evidence,
and the string alone stays a string.

A revocation list is the station's statement of which certificates stopped being
good and from when. It is exported, dated, and signed; the ledger holds the same
facts as entries, so a revocation cannot be quietly removed.
"""
import base64
import datetime
import json

from . import keys
from .canon import canon

VERSION = 1
KIND_PROVISION = "qareen-provision"
KIND_CERT = "qareen-device-cert"
KIND_REVOCATION = "qareen-revocation"
KIND_REVOCATIONS = "qareen-revocations"


def _now(unix):
    return datetime.datetime.fromtimestamp(unix, datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def _envelope(key, message):
    body = canon(message)
    return {
        "alg": keys.ALG,
        "key_fingerprint": keys.fingerprint(key.public_key()),
        "message": message,
        "message_b64": base64.b64encode(body).decode("ascii"),
        "sig_b64": base64.b64encode(keys.sign(key, body)).decode("ascii"),
    }


def check(envelope, pub, kind) -> str:
    """Return "" when the envelope verifies and is the kind asked for."""
    if not isinstance(envelope, dict):
        return "not an object"
    if envelope.get("alg") != keys.ALG:
        return "unknown algorithm %r" % (envelope.get("alg"),)
    try:
        body = base64.b64decode(envelope["message_b64"], validate=True)
        sig = base64.b64decode(envelope["sig_b64"], validate=True)
    except (KeyError, ValueError):
        return "no readable message or signature"
    message = envelope.get("message")
    if not isinstance(message, dict):
        return "no parsed message beside the signature"
    if canon(message) != body:
        return "the message beside the signature is not the message that was signed"
    if message.get("kind") != kind:
        return "not a %s (it says %r)" % (kind, message.get("kind"))
    if message.get("v") != VERSION:
        return "version %r, this reader takes %d" % (message.get("v"), VERSION)
    if keys.fingerprint(pub) != envelope.get("key_fingerprint"):
        return "signed by a key other than the one supplied"
    if not keys.verify(pub, body, sig):
        return "the signature does not verify over these bytes"
    return ""


# -- provisioning ---------------------------------------------------------

def provision_message(serial, device_pub_der, key_id, algorithm, challenge,
                      challenge_sig, readback_sha256, issued_unix, station_fp):
    return {
        "v": VERSION,
        "kind": KIND_PROVISION,
        "station": station_fp,
        "serial": serial,
        "device_pub": base64.b64encode(device_pub_der).decode("ascii"),
        "device_key_id": int(key_id),
        "algorithm": algorithm,
        "challenge": base64.b64encode(challenge).decode("ascii"),
        "challenge_sig": base64.b64encode(challenge_sig).decode("ascii"),
        "efuse_readback_sha256": readback_sha256,
        "issued_at": _now(issued_unix),
        "issued_unix": int(issued_unix),
    }


def provision(serial, device_pub, key_id, algorithm, challenge, challenge_sig,
              readback_sha256, issued_unix, station_key):
    """Sign a provisioning record, but only after the challenge signature checks out.

    This is the step that separates a proof from a claim: the station verifies what
    the device signed before it writes anything down.
    """
    der = keys.public_der(device_pub)
    if not _verify_challenge(device_pub, algorithm, challenge, challenge_sig):
        raise ValueError("the device did not sign the station's challenge with the key it "
                         "claims to hold: this is a claim, not a provisioning")
    if len(challenge) != 32:
        raise ValueError("a challenge is 32 bytes; this one is %d" % len(challenge))
    fp = keys.fingerprint(station_key.public_key())
    msg = provision_message(serial, der, key_id, algorithm, challenge, challenge_sig,
                            readback_sha256, issued_unix, fp)
    return _envelope(station_key, msg)


def _verify_challenge(device_pub, algorithm, challenge, sig) -> bool:
    if algorithm == "rsa-pss-sha256":
        return keys.verify_rsa_pss(device_pub, challenge, sig)
    if algorithm == "ecdsa-p256-sha256":
        return keys.verify(device_pub, challenge, sig)
    return False


def device_public_key(record):
    """The device's public key, from a provisioning record or a certificate."""
    msg = record.get("message") if "message" in record else record
    return keys.load_der_public(base64.b64decode(msg["device_pub"]))


def cert_message(record_message, issued_unix, station_fp):
    """The certificate a verifier holds: the binding, and nothing it cannot check."""
    return {
        "v": VERSION,
        "kind": KIND_CERT,
        "station": station_fp,
        "serial": record_message["serial"],
        "device_pub": record_message["device_pub"],
        "device_key_id": record_message["device_key_id"],
        "algorithm": record_message["algorithm"],
        "efuse_readback_sha256": record_message.get("efuse_readback_sha256"),
        "issued_at": _now(issued_unix),
        "issued_unix": int(issued_unix),
        "provision_challenge": record_message["challenge"],
        "provision_challenge_sig": record_message["challenge_sig"],
    }


def certificate(record, issued_unix, station_key):
    why = check(record, station_key.public_key(), KIND_PROVISION)
    if why:
        raise ValueError("the provisioning record does not verify: %s" % why)
    msg = cert_message(record["message"], issued_unix,
                       keys.fingerprint(station_key.public_key()))
    return _envelope(station_key, msg)


# -- revocation -----------------------------------------------------------

def revoke(serial, at_unix, reason, station_key, station_fp=None):
    """A revocation is signed when it is written, not when it is exported.

    The ledger entry and the exported list used to be the only two halves of this,
    and only the list was signed: anything that could write the ledger file could
    make the station put its signature on a revocation it never issued. The
    signature now sits on the record itself, so the export signs a list of records
    that each already carry the station's word.
    """
    fp = station_fp or keys.fingerprint(station_key.public_key())
    msg = {
        "v": VERSION,
        "kind": KIND_REVOCATION,
        "station": fp,
        "serial": serial,
        "at_unix": int(at_unix),
        "at": _now(at_unix),
        "reason": reason,
    }
    return _envelope(station_key, msg)


def revocation_list(entries, made_unix, station_key):
    """Export the list a verifier is handed. The ledger stays the record of truth."""
    fp = keys.fingerprint(station_key.public_key())
    msg = {
        "v": VERSION,
        "kind": KIND_REVOCATIONS,
        "station": fp,
        "made_at": _now(made_unix),
        "made_unix": int(made_unix),
        "revocations": sorted(
            [{"serial": e["serial"], "at_unix": e["at_unix"], "at": e["at"],
              "reason": e.get("reason") or ""} for e in entries],
            key=lambda e: (e["serial"], e["at_unix"])),
    }
    return _envelope(station_key, msg)


def revoked_at(envelope, serial):
    """When this serial was revoked, or None. The envelope must already verify."""
    msg = envelope.get("message") or {}
    times = [r["at_unix"] for r in msg.get("revocations", []) if r.get("serial") == serial]
    return max(times) if times else None


def load(path):
    with open(path, "rb") as f:
        return json.loads(f.read().decode("utf-8"))
