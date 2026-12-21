"""The evidence hash chain, exactly as components/qareen/src/core/hb_chain.c builds it.

    h_0 = 32 zero bytes
    h_n = SHA-256(h_{n-1} || LE32(n) || record_bytes)

The counter is the record's position in the chain, 1-based, little endian, and it
is hashed, so a record cannot be moved to another position without breaking every
later link. The "record" is the metadata file's bytes, not the artifact: the
artifact is bound in by the SHA-256 the metadata record carries.

tests/chain_xcheck.py compiles hb_chain.c from a firmware checkout and compares
its head with this implementation over the same records.
"""
import hashlib
import struct

GENESIS = b"\x00" * 32


def step(prev: bytes, counter: int, record: bytes) -> bytes:
    if len(prev) != 32:
        raise ValueError("prev must be 32 bytes")
    return hashlib.sha256(prev + struct.pack("<I", counter) + record).digest()


def head_from_records(records) -> bytes:
    head = GENESIS
    for i, rec in enumerate(records, start=1):
        head = step(head, i, rec)
    return head
