"""Build a case directory in the device's own layout.

The format strings below are copied from hb_evidence.c, not invented: the
metadata record, the index line, case.json and the chain state are the bytes that
file writes. tests/run_tests.py pins them with golden hashes so a drift in this
builder fails the suite, and tests/chain_xcheck.py compares the chain head this
package computes with the head hb_chain.c computes over the same records.

A fixture is not evidence. It exists so the verifier can be tested against every
way a case can be wrong, before there is a device to take one from.
"""
import hashlib
import json
import os

from . import chain

RULES = "rules-1"
PARSER = "parser-1"
FW = "0.4.0-dev"


def artifact_name(source_name, data):
    """The name the writer gives an artifact: <stem>-<first 16 hex of the digest>.json."""
    stem = source_name.split(".")[0][:16]
    return "%s-%.16s.json" % (stem, hashlib.sha256(data).hexdigest())


def metadata_bytes(fname, data, source="fixture", assessment="ASM-0001",
                   time_unix=1767225600, time_source="sntp", monotonic_ms=1000,
                   rules=RULES, parser=PARSER, fw=FW):
    return (
        '{"file":"%s","bytes":%d,"sha256":"%s","source":"%s","assessment":"%s",'
        '"time_unix":%d,"time_source":"%s","monotonic_ms":%d,"anchor":"none",'
        '"rules":"%s","parser":"%s","fw":"%s"}\n'
        % (fname, len(data), hashlib.sha256(data).hexdigest(), source, assessment,
           time_unix, time_source, monotonic_ms, rules, parser, fw)
    ).encode()


def index_line(fname, sha256, n, ms=1000, rules=RULES, parser=PARSER):
    return ('{"file":"%s","sha256":"%s","n":%d,"ms":%d,"rules":"%s","parser":"%s"}\n'
            % (fname, sha256, n, ms, rules, parser)).encode()


def build_case(root, case_id="CASE-9001", name="fixture", device=None,
               payloads=None, time_source="sntp", base_unix=1767225600,
               legacy_state=False, write_state=True):
    """Write a case under `root` and return the chain head as bytes."""
    if payloads is None:
        payloads = [(b"record one\n", "one.txt"), (b"record two\n", "two.txt"),
                    (b"record three\n", "three.txt")]
    case_dir = os.path.join(root, "cases", case_id)
    for sub in ("captures", "metadata"):
        os.makedirs(os.path.join(case_dir, sub), exist_ok=True)

    with open(os.path.join(case_dir, "case.json"), "w") as f:
        f.write('{"case":"%s","name":"%s","rules":"%s","parser":"%s","fw":"%s","anchor":"none"}\n'
                % (case_id, name, RULES, PARSER, FW))

    head = chain.GENESIS
    index = []
    for i, (data, src) in enumerate(payloads, start=1):
        fname = artifact_name(src, data)
        with open(os.path.join(case_dir, "captures", fname), "wb") as f:
            f.write(data)
        t = base_unix + i * 60 if time_source == "sntp" else -1
        meta = metadata_bytes(fname, data, time_unix=t, time_source=time_source,
                              monotonic_ms=1000 * i)
        with open(os.path.join(case_dir, "metadata", fname + ".json"), "wb") as f:
            f.write(meta)
        head = chain.step(head, i, meta)
        index.append(index_line(fname, hashlib.sha256(data).hexdigest(), i, ms=1000 * i))

    with open(os.path.join(case_dir, "index.jsonl"), "wb") as f:
        f.write(b"".join(index))

    if write_state:
        state = '{"count":%u,"head":"%s"}\n' % (len(payloads), head.hex())
        if legacy_state:
            path = os.path.join(case_dir, "chain.json")
        else:
            os.makedirs(os.path.join(root, "chain"), exist_ok=True)
            path = os.path.join(root, "chain", case_id + ".json")
        with open(path, "w") as f:
            f.write(state)

    if device:
        # A fixture's stand-in for the device id a real case does not carry. The
        # station reads it as the operator's statement, never as the device's.
        with open(os.path.join(root, "device.txt"), "w") as f:
            f.write(device + "\n")
    return head
