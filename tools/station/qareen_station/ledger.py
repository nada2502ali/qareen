"""The station's ledger: every receipt it ever signed, in order, in a hash chain.

The ledger is the station's answer to the one thing the device cannot do. A
consistent-pair restore moves every value the device reads, so the device reports
a clean chain because from the inside it is one (docs/ROLLBACK.md in the firmware
tree says so in the same words). The station, holding what it countersigned
before, can tell that a case claiming four records is shorter than the twelve it
saw.

It is a hash chain for the same reason the evidence chain is one: the station
should not be able to quietly rewrite its own history either. Entry h is the
SHA-256 of the entry with h removed, and each entry names the previous h.
"""
import json
import os

from . import receipt as receipt_mod
from .canon import canon

GENESIS_PREV = "0" * 64


def _entry_hash(entry) -> str:
    body = {k: v for k, v in entry.items() if k != "h"}
    import hashlib
    return hashlib.sha256(canon(body)).hexdigest()


def load(path):
    entries = []
    if not os.path.exists(path):
        return entries
    with open(path, "rb") as f:
        for lineno, line in enumerate(f.read().decode("utf-8", "replace").splitlines(), start=1):
            if not line.strip():
                continue
            entries.append(json.loads(line))
    return entries


def append(path, receipt) -> dict:
    entries = load(path)
    seq = len(entries) + 1
    prev = entries[-1]["h"] if entries else GENESIS_PREV
    entry = {"seq": seq, "prev": prev, "receipt": receipt}
    entry["h"] = _entry_hash(entry)
    with open(path, "ab") as f:
        f.write(canon(entry) + b"\n")
        f.flush()
        os.fsync(f.fileno())
    return entry


def _kind_of(envelope):
    return ((envelope or {}).get("message") or {}).get("kind") if isinstance(envelope, dict) else None


def verify(path, pub) -> list:
    """Return a list of problems; empty means the ledger is intact and every entry verifies.

    An entry is checked as what it says it is. A ledger holds more than receipts now:
    a provisioning record and a revocation are signed envelopes of their own kinds,
    and checking them as receipts is how this verifier came to reject the ledger's
    own revocation entries with "unknown algorithm None".
    """
    from . import identity
    problems = []
    prev = GENESIS_PREV
    for i, entry in enumerate(load(path), start=1):
        if entry.get("seq") != i:
            problems.append("entry %d says seq %r" % (i, entry.get("seq")))
        if entry.get("prev") != prev:
            problems.append("entry %d does not link to the entry before it" % i)
        if entry.get("h") != _entry_hash(entry):
            problems.append("entry %d does not hash to its own h" % i)
        env = entry.get("receipt")
        kind = _kind_of(env)
        if kind == identity.KIND_PROVISION:
            why = identity.check(env, pub, identity.KIND_PROVISION)
        elif kind == identity.KIND_REVOCATION:
            why = identity.check(env, pub, identity.KIND_REVOCATION)
        else:
            why = receipt_mod.verify(env, pub)
        if why:
            problems.append("entry %d: %s" % (i, why))
        prev = entry.get("h")
    return problems


def for_device(entries, device, case_id):
    out = []
    for e in entries:
        m = (e.get("receipt") or {}).get("message") or {}
        if m.get("case") != case_id:
            continue
        if (m.get("device") or "") != (device or ""):
            continue
        out.append(m)
    return out


def entries_for_device(entries, device, case_id):
    """The whole ledger entries, not just their messages, for a device and case."""
    return [e for e in entries
            if ((e.get("receipt") or {}).get("message") or {}).get("case") == case_id
            and (((e.get("receipt") or {}).get("message") or {}).get("device") or "") == (device or "")]


def newest(entries, device, case_id):
    found = for_device(entries, device, case_id)
    if not found:
        return None
    return max(found, key=lambda m: (m.get("taken_unix") or 0, m.get("count") or 0))
