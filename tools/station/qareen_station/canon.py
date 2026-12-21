"""Canonical bytes: what the station signs, and what a case's content digest covers.

Two different jobs, kept apart on purpose.

The canonical JSON form is what a signature covers, so it has to be reproducible
by anyone: sorted keys, no spaces, ASCII escapes only, no trailing newline. A
verifier re-encodes the message it was handed and requires the result to be the
bytes that were signed, so a receipt that has been reordered or re-spaced is
refused rather than silently re-signed over different bytes.

The case digest covers the content, not the container: every file's kind, its name
and the SHA-256 of its bytes, in the order the case is written. Two exports of the
same case in different containers produce the same digest, and moving a record
from captures/ to metadata/ changes it.
"""
import hashlib
import json

from .caseread import name_ok


def canon(obj) -> bytes:
    return json.dumps(obj, sort_keys=True, separators=(",", ":"),
                      ensure_ascii=True, allow_nan=False).encode("ascii")


def case_files(case):
    """Yield (kind, name, bytes) in the order a case is written, or None for a missing file."""
    def read(path):
        try:
            with open(path, "rb") as f:
                return f.read()
        except OSError:
            return None

    import os
    yield "case", "case.json", read(os.path.join(case.case_dir, "case.json"))
    yield "index", "index.jsonl", read(os.path.join(case.case_dir, "index.jsonl"))
    if case.chain_state_path:
        yield "chain_state", os.path.basename(case.chain_state_path), read(case.chain_state_path)
    if case.chain_sig is not None:
        yield "checkpoint", "chain.sig", case.chain_sig
    for e in case.index:
        f = e.get("file")
        if isinstance(f, str) and name_ok(f):
            yield "metadata", f + ".json", case.metadata_bytes(f)
    for e in case.index:
        f = e.get("file")
        if isinstance(f, str) and name_ok(f):
            yield "capture", f, case.artifact_bytes(f)


def case_digest(case) -> str:
    h = hashlib.sha256()
    for kind, name, data in case_files(case):
        if data is None:
            data = b"\x00missing"
        h.update(kind.encode("ascii"))
        h.update(b"\x00")
        h.update(name.encode("utf-8", "replace"))
        h.update(b"\x00")
        h.update(hashlib.sha256(data).digest())
    return h.hexdigest()
