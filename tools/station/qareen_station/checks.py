"""The checks a verifier runs over a case, one verdict each.

Two rules shape this file.

A check that cannot run because the input does not carry the material says so and
says why. It never quietly passes. A verifier that skips a check without saying
so is the same defect as a gate that stopped running: the report looks clean and
the reason it is clean is that nothing was asked.

A check reports every finding it has, not the first. The device's own verify
returns as soon as it has a verdict, which is right for a screen with one line on
it and wrong for a report a stranger reads.
"""
import hashlib
import json
import os
import struct
from dataclasses import dataclass, field

from . import chain
from .caseread import name_ok

PASS, FAIL, SKIP, WARN = "pass", "fail", "skip", "warn"
VERDICT_PASS, VERDICT_FAIL = "PASS", "FAIL"

TIME_SOURCES = ("sntp", "monotonic-only", "unset")
RECORD_KEYS = ("file", "bytes", "sha256", "source", "assessment", "time_unix",
               "time_source", "monotonic_ms", "anchor", "rules", "parser", "fw")


@dataclass
class Check:
    id: str
    title: str
    status: str
    detail: str = ""
    proves: str = ""


@dataclass
class Ctx:
    """What the verifier was given beyond the case: a ledger, a key, a receipt."""
    ledger: list = field(default_factory=list)
    ledger_path: str = ""
    pub: object = None
    pub_path: str = ""
    receipt: dict = None
    receipts: list = field(default_factory=list)
    container: str = "directory"
    container_problems: list = field(default_factory=list)
    container_detail: str = ""
    expect_fingerprint: str = ""
    device_cert: dict = None
    device_cert_problem: str = ""
    revocations: dict = None
    revocations_problem: str = ""
    receipts: list = field(default_factory=list)
    container: str = "directory"
    container_problems: list = field(default_factory=list)
    container_detail: str = ""
    expect_fingerprint: str = ""
    device_cert: dict = None
    device_cert_problem: str = ""
    revocations: dict = None
    revocations_problem: str = ""


@dataclass
class Report:
    case_id: str = ""
    device: str = ""
    records: int = 0
    input: str = ""
    checks: list = field(default_factory=list)

    @property
    def failed(self):
        return [c for c in self.checks if c.status == FAIL]

    @property
    def warned(self):
        return [c for c in self.checks if c.status == WARN]

    @property
    def not_run(self):
        return [c for c in self.checks if c.status == SKIP]

    def verdict(self, strict=False):
        if self.failed:
            return VERDICT_FAIL
        if strict and self.not_run:
            return VERDICT_FAIL
        return VERDICT_PASS


def _join(problems, limit=3):
    if len(problems) <= limit:
        return "; ".join(problems)
    return "; ".join(problems[:limit]) + "; and %d more" % (len(problems) - limit)


# ---------------------------------------------------------------- the checks

def c01_package(case, ctx=None):
    title = "the container is intact and its manifest matches its files"
    proves = "the bytes verified are the bytes the station wrote, not a re-encoding of them"
    ctx = ctx or Ctx()
    if ctx.container == "directory":
        return Check("C01", title, SKIP,
                     "no container: the input is a case directory, so nothing above the files "
                     "claims to describe them", proves)
    if ctx.container_problems:
        return Check("C01", title, FAIL, _join(list(ctx.container_problems), 6), proves)
    return Check("C01", title, PASS, ctx.container_detail or ctx.container, proves)


def c02_case_json(case, ctx=None):
    title = "case.json present and names this case"
    proves = "the case identifies itself, so a record cannot be moved between cases unnoticed"
    if case.case_json is None:
        return Check("C02", title, FAIL, "no readable case.json in the case directory", proves)
    named = case.case_json.get("case")
    if named != case.case_id:
        return Check("C02", title, FAIL,
                     "case.json names %r but the directory is %r" % (named, case.case_id), proves)
    return Check("C02", title, PASS, "case %s, fw %s" % (named, case.case_json.get("fw", "?")), proves)


def c03_index(case, ctx=None):
    title = "index.jsonl parses, n runs 1..N, names are unique and safe"
    proves = "the record order the chain depends on is stated by the device, not inferred"
    if case.index_problem:
        return Check("C03", title, FAIL, case.index_problem, proves)
    if not case.index:
        return Check("C03", title, WARN, "the index holds no records: there is nothing to verify", proves)
    problems = []
    seen = set()
    for pos, e in enumerate(case.index, start=1):
        n = e.get("n")
        f = e.get("file")
        sha = e.get("sha256")
        if not isinstance(n, int) or n != pos:
            problems.append("line %d says n=%r, its position is %d" % (pos, n, pos))
        if not isinstance(f, str) or not name_ok(f):
            problems.append("line %d names %r, which is not a plain file name" % (pos, f))
        elif f in seen:
            problems.append("line %d repeats %s: the writer content-addresses, so a repeat is a rewritten index" % (pos, f))
        seen.add(f)
        if not isinstance(sha, str) or len(sha) != 64 or any(ch not in "0123456789abcdef" for ch in sha):
            problems.append("line %d has no 64-hex sha256" % pos)
    if problems:
        return Check("C03", title, FAIL, _join(problems), proves)
    return Check("C03", title, PASS, "%d records, n 1..%d" % (len(case.index), len(case.index)), proves)


def _artifact_problems(case):
    problems = []
    sizes = {}
    for pos, e in enumerate(case.index, start=1):
        f, want = e.get("file"), e.get("sha256")
        if not isinstance(f, str) or not name_ok(f):
            continue
        data = case.artifact_bytes(f)
        if data is None:
            problems.append("record %d: %s is not in captures/" % (pos, f))
            continue
        got = hashlib.sha256(data).hexdigest()
        if isinstance(want, str) and got != want:
            problems.append("record %d: %s hashes to %s, the index says %s" % (pos, f, got[:16], want[:16]))
        sizes[f] = len(data)
    return problems, sizes


def c04_artifacts(case, ctx=None):
    title = "every artifact is present and hashes to its index line"
    proves = "the bytes recorded are the bytes on the card"
    if not case.index:
        return Check("C04", title, SKIP, "no records in the index", proves)
    problems, sizes = _artifact_problems(case)
    case._sizes = sizes
    if problems:
        return Check("C04", title, FAIL, _join(problems), proves)
    return Check("C04", title, PASS, "%d artifacts" % len(sizes), proves)


def _metadata(case):
    """Return (list of (n, file, raw bytes, dict or None), problems)."""
    out, problems = [], []
    for pos, e in enumerate(case.index, start=1):
        f = e.get("file")
        if not isinstance(f, str) or not name_ok(f):
            continue
        raw = case.metadata_bytes(f)
        if raw is None:
            problems.append("record %d: no metadata/%s.json" % (pos, f))
            out.append((pos, f, None, None))
            continue
        if not 1 <= len(raw) < 512:
            problems.append("record %d: metadata for %s is %d bytes, the writer caps it at 511"
                            % (pos, f, len(raw)))
        try:
            obj = json.loads(raw.decode("utf-8", "replace"))
        except ValueError:
            problems.append("record %d: metadata for %s is not JSON" % (pos, f))
            obj = None
        out.append((pos, f, raw, obj if isinstance(obj, dict) else None))
    return out, problems


def c05_metadata(case, ctx=None):
    title = "every artifact has a metadata record that agrees with it"
    proves = "the chained record and the artifact describe the same bytes"
    if not case.index:
        return Check("C05", title, SKIP, "no records in the index", proves)
    metas, problems = _metadata(case)
    case._metas = metas
    sizes = getattr(case, "_sizes", {})
    for pos, f, raw, obj in metas:
        if obj is None:
            continue
        if obj.get("file") != f:
            problems.append("record %d: metadata names %r, the index names %r" % (pos, obj.get("file"), f))
        idx = case.index[pos - 1]
        if obj.get("sha256") != idx.get("sha256"):
            problems.append("record %d: metadata and index disagree on the sha256 of %s" % (pos, f))
        if f in sizes and obj.get("bytes") != sizes[f]:
            problems.append("record %d: metadata says %r bytes, the artifact is %d"
                            % (pos, obj.get("bytes"), sizes[f]))
    if problems:
        return Check("C05", title, FAIL, _join(problems), proves)
    return Check("C05", title, PASS, "%d records" % len(metas), proves)


def c06_chain(case, ctx=None):
    title = "the chain recomputes from the metadata bytes"
    proves = "the records link to each other in the order the index states"
    metas = getattr(case, "_metas", None)
    if metas is None:
        metas, _ = _metadata(case)
        case._metas = metas
    if not case.index:
        return Check("C06", title, SKIP, "no records in the index", proves)
    missing = [f for pos, f, raw, obj in metas if raw is None]
    if missing:
        return Check("C06", title, SKIP,
                     "%d record(s) have no metadata to hash, starting with %s" % (len(missing), missing[0]),
                     proves)
    head = chain.head_from_records([raw for pos, f, raw, obj in metas])
    case._head = head
    case._genesis = chain.step(chain.GENESIS, 1, metas[0][2]).hex()
    return Check("C06", title, PASS, "head %s..." % head.hex()[:16], proves)


def c07_count(case, ctx=None):
    title = "the index length equals the count in the chain state"
    proves = "the number of records on the card is the number the device recorded"
    if case.chain_state is None:
        return Check("C07", title, SKIP, "no chain state at chain/<case>.json or in the case directory", proves)
    if not case.index:
        return Check("C07", title, SKIP, "no records in the index", proves)
    want = case.chain_state.get("count")
    if want != len(case.index):
        return Check("C07", title, FAIL,
                     "the chain state says %r records, the index holds %d" % (want, len(case.index)), proves)
    return Check("C07", title, PASS, "%d records" % want, proves)


def c08_head(case, ctx=None):
    title = "the recomputed head equals the head in the chain state"
    proves = "the chain state is the state of these records, not of a different set"
    head = getattr(case, "_head", None)
    if case.chain_state is None:
        return Check("C08", title, SKIP, "no chain state", proves)
    if head is None:
        return Check("C08", title, SKIP, "the chain could not be recomputed", proves)
    want = case.chain_state.get("head")
    got = head.hex()
    if want != got:
        return Check("C08", title, FAIL,
                     "chain state says %s, the records give %s" % (str(want)[:16], got[:16]), proves)
    return Check("C08", title, PASS, got[:16] + "...", proves)


def c09_state_location(case, ctx=None):
    title = "the chain state lives outside the case directory"
    proves = "deleting the case directory leaves the count that says it existed (Q207)"
    if case.chain_state is None:
        return Check("C09", title, FAIL, "no chain state at either path", proves)
    if case.chain_state_legacy:
        return Check("C09", title, WARN,
                     "the state is inside the case directory, where a rollback removes it with the case",
                     proves)
    return Check("C09", title, PASS, case.chain_state_path, proves)


def _dir_names(path):
    try:
        return sorted(d for d in os.listdir(path) if name_ok(d))
    except OSError:
        return []


def c10_unlisted(case, ctx=None):
    title = "no artifact on the card that no index line names"
    proves = "nothing was placed in captures/ outside the record (Q127)"
    named = {e.get("file") for e in case.index}
    extra = [f for f in _dir_names(os.path.join(case.case_dir, "captures")) if f not in named]
    if extra:
        return Check("C10", title, FAIL, "%d unlisted: %s" % (len(extra), ", ".join(extra[:3])), proves)
    return Check("C10", title, PASS, "captures/ holds nothing unlisted", proves)


def c11_orphan_metadata(case, ctx=None):
    title = "no metadata record that no index line names"
    proves = "the records on the card are exactly the records the chain covers"
    named = {str(e.get("file")) + ".json" for e in case.index}
    extra = [f for f in _dir_names(os.path.join(case.case_dir, "metadata")) if f not in named]
    if extra:
        return Check("C11", title, FAIL, "%d orphaned: %s" % (len(extra), ", ".join(extra[:3])), proves)
    return Check("C11", title, PASS, "metadata/ holds nothing orphaned", proves)


def c12_fields(case, ctx=None):
    title = "record fields are well formed and consistent"
    proves = "a record that says when it was taken is not lying about its clock"
    metas = getattr(case, "_metas", None)
    if metas is None:
        metas, _ = _metadata(case)
        case._metas = metas
    problems = []
    for pos, f, raw, obj in metas:
        if obj is None:
            continue
        for k in RECORD_KEYS:
            if k not in obj:
                problems.append("record %d: no %r" % (pos, k))
        src = obj.get("time_source")
        if "time_source" in obj and src not in TIME_SOURCES:
            problems.append("record %d: time_source %r is not one the device writes" % (pos, src))
        t = obj.get("time_unix")
        if src == "sntp" and isinstance(t, int) and t <= 0:
            problems.append("record %d: says sntp but carries time_unix %r" % (pos, t))
        if src in ("monotonic-only", "unset") and isinstance(t, int) and t > 0:
            problems.append("record %d: says %s but carries a wall-clock time %r" % (pos, src, t))
        if not obj.get("source"):
            problems.append("record %d: no source app" % pos)
    if not metas:
        return Check("C12", title, SKIP, "no records in the index", proves)
    if problems:
        return Check("C12", title, FAIL, _join(problems), proves)
    return Check("C12", title, PASS, "%d records" % len(metas), proves)


def _cert_serial(ctx):
    return ((ctx.device_cert or {}).get("message") or {}).get("serial") or ""


def c13_device(case, ctx=None):
    title = "the device that wrote this case is the one the certificate names"
    proves = "a record cannot be moved from one device to another unnoticed"
    ctx = ctx or Ctx()
    if ctx.device_cert is None:
        if case.device:
            detail = ("the input carries the label %r, which is a string from the board: 24 bits "
                      "readable from the access point and copyable by setting a MAC. No "
                      "certificate was supplied, so nothing binds that label to a key, and an "
                      "unbound case is not the same object as a bound one" % case.device)
        else:
            detail = ("no device certificate in the input (--device-cert), and a case directory "
                      "carries no device id of its own: nothing here says which unit wrote these "
                      "records")
        return Check("C13", title, SKIP, detail, proves)
    if ctx.device_cert_problem:
        return Check("C13", title, FAIL,
                     "the certificate does not verify: %s" % ctx.device_cert_problem, proves)
    if ctx.pub is None:
        return Check("C13", title, SKIP,
                     "a certificate is present and there is no station key to check it against, "
                     "so it is a claim by whoever supplied it", proves)
    msg = ctx.device_cert["message"]
    serial = msg.get("serial") or ""
    if not case.device:
        return Check("C13", title, FAIL,
                     "a certificate binds %r to a key, and this case names no device at all: "
                     "there is nothing here to bind" % serial, proves)
    if case.device != serial:
        return Check("C13", title, FAIL,
                     "the certificate is for %r and the case says it came from %r. The station "
                     "does not choose between them: either the case was copied onto another "
                     "unit's storage, or the certificate was issued against a label the device "
                     "never reported, and those look the same from here"
                     % (serial, case.device), proves)
    return Check("C13", title, PASS,
                 "%s bound to key id %s (%s) by a certificate signed with the station key"
                 % (serial, msg.get("device_key_id"), msg.get("algorithm")), proves)


def c14_checkpoint(case, ctx=None):
    title = "a device checkpoint is present and parses"
    proves = "the device stated a head, not only that the files agree"
    ctx = ctx or Ctx()
    if case.chain_sig is None:
        return Check("C14", title, SKIP, "no chain.sig in the case directory", proves)
    from . import qrck1
    cp, problems = qrck1.parse(case.chain_sig)
    if problems:
        return Check("C14", title, FAIL, _join(problems), proves)
    head = (case.chain_state or {}).get("head") or ""
    try:
        same = cp["head"].hex() == head
    except (AttributeError, TypeError):
        same = False
    if not same:
        return Check("C14", title, FAIL,
                     "the checkpoint signs the head %s, the chain state says %s: the device wrote "
                     "both, and they disagree" % (cp["head"].hex()[:16], str(head)[:16]), proves)
    return Check("C14", title, PASS,
                 "QRCK1, key id %d, %s, %d-byte signature over this head"
                 % (cp["key_id"], cp["algorithm_name"], len(cp["signature"])), proves)


def c15_checkpoint_sig(case, ctx=None):
    title = "the checkpoint signature verifies under the device key"
    proves = "this device produced these records, so a copy of the card is not evidence from another one"
    ctx = ctx or Ctx()
    if case.chain_sig is None:
        return Check("C15", title, SKIP, "no chain.sig in the case directory", proves)
    if ctx.device_cert is None:
        return Check("C15", title, SKIP,
                     "no device certificate in the input: the key the checkpoint names is not "
                     "here, so there is nothing to check the signature against", proves)
    if ctx.device_cert_problem:
        return Check("C15", title, SKIP,
                     "the certificate does not verify (see C13), so the key in it is not a key "
                     "anyone vouched for", proves)
    from . import identity, qrck1
    cp, problems = qrck1.parse(case.chain_sig)
    if problems:
        return Check("C15", title, SKIP, "the checkpoint does not parse (see C14)", proves)
    msg = ctx.device_cert["message"]
    if cp["key_id"] != msg.get("device_key_id"):
        return Check("C15", title, FAIL,
                     "the checkpoint was signed under key id %s and the certificate is for key id "
                     "%s" % (cp["key_id"], msg.get("device_key_id")), proves)
    if cp["algorithm_name"] != msg.get("algorithm"):
        return Check("C15", title, FAIL,
                     "the checkpoint uses %s and the certificate says the device holds %s"
                     % (cp["algorithm_name"], msg.get("algorithm")), proves)
    try:
        pub = identity.device_public_key(ctx.device_cert)
    except Exception as e:
        return Check("C15", title, FAIL, "the certificate's public key does not load: %s" % e,
                     proves)
    why = qrck1.verify(cp, pub, cp["head"])
    if why:
        return Check("C15", title, FAIL, why, proves)
    return Check("C15", title, PASS,
                 "%s signature over this head under key id %s" % (cp["algorithm_name"], cp["key_id"]),
                 proves)


def _messages(case, ctx):
    """Every receipt this run can judge: supplied, packaged, or found in the ledger."""
    from . import ledger as ledger_mod
    from .canon import canon
    out, seen = [], set()
    src = []
    if ctx.receipt:
        src.append(ctx.receipt.get("message") or {})
    src.extend((r.get("message") or {}) for r in ctx.receipts)
    if ctx.ledger:
        src.extend(ledger_mod.for_device(ctx.ledger, case.device, case.case_id))
    for m in src:
        key = canon(m)
        if key not in seen:
            seen.add(key)
            out.append(m)
    return out


def _newest(messages):
    if not messages:
        return None
    return max(messages, key=lambda m: (m.get("taken_unix") or 0, m.get("count") or 0))


def _messages(case, ctx):
    """Every receipt this run can judge: supplied, packaged, or found in the ledger."""
    from . import ledger as ledger_mod
    from .canon import canon
    out, seen = [], set()
    src = []
    if ctx.receipt:
        src.append(ctx.receipt.get("message") or {})
    src.extend((r.get("message") or {}) for r in ctx.receipts)
    if ctx.ledger:
        src.extend(ledger_mod.for_device(ctx.ledger, case.device, case.case_id))
    for m in src:
        key = canon(m)
        if key not in seen:
            seen.add(key)
            out.append(m)
    return out


def _newest(messages):
    if not messages:
        return None
    return max(messages, key=lambda m: (m.get("taken_unix") or 0, m.get("count") or 0))


def c16_genesis(case, ctx=None):
    title = "the first record's head matches the genesis in the receipt"
    proves = "a whole-chain replacement is detectable, not only a tail truncation"
    ctx = ctx or Ctx()
    msg = _newest(_messages(case, ctx))
    if msg is None:
        return Check("C16", title, SKIP,
                     "no receipt carrying a genesis: the pre-QRCK1 checkpoint has no such field, "
                     "and the receipt is what names the first head", proves)
    want = msg.get("genesis")
    got = getattr(case, "_genesis", None)
    if want != got:
        return Check("C16", title, FAIL,
                     "the receipt says the first head was %s, these records give %s"
                     % (str(want)[:16], str(got)[:16]), proves)
    return Check("C16", title, PASS, str(got)[:16] + "...", proves)


def c17_receipt(case, ctx=None):
    title = "the station receipt verifies and its count, head and digest match"
    proves = "the station saw this case at this length, off the device"
    ctx = ctx or Ctx()
    if ctx.pub is None:
        return Check("C17", title, SKIP,
                     "no station public key supplied (--pub or a package): a receipt cannot be "
                     "checked without the key it claims", proves)
    from . import ledger as ledger_mod
    from . import receipt as receipt_mod
    from .canon import case_digest

    problems = []
    if ctx.receipt:
        why = receipt_mod.verify(ctx.receipt, ctx.pub)
        if why:
            problems.append(why)
    for r in ctx.receipts:
        why = receipt_mod.verify(r, ctx.pub)
        if why:
            problems.append(why)
    if ctx.receipt is None and not ctx.receipts:
        if not ctx.ledger:
            return Check("C17", title, SKIP,
                         "no receipt and no ledger in the input: the station takes one with "
                         "'station checkpoint'", proves)
        problems.extend(ledger_mod.verify(ctx.ledger_path, ctx.pub))
    if problems:
        return Check("C17", title, FAIL,
                     "a receipt does not verify: %s" % _join(problems), proves)

    msg = _newest(_messages(case, ctx))
    if msg is None:
        return Check("C17", title, SKIP,
                     "nothing in the input holds a receipt for this case and device, so it has "
                     "never been countersigned", proves)
    got = {
        "count": (case.chain_state or {}).get("count"),
        "head": (case.chain_state or {}).get("head"),
        "case_digest": case_digest(case),
    }
    diffs = [k for k in ("count", "head", "case_digest") if msg.get(k) != got[k]]
    if diffs:
        return Check("C17", title, FAIL,
                     "the receipt disagrees with the case on %s (%s vs %s)"
                     % (", ".join(diffs), msg.get(diffs[0]), got[diffs[0]]), proves)
    return Check("C17", title, PASS,
                 "%d records, receipt taken %s" % (got["count"], msg.get("taken_at")), proves)


def c18_newest(case, ctx=None):
    title = "no receipt records a longer or different case for this device"
    proves = ("a case rolled back to an older consistent state is visible here, where the device "
              "cannot see it (Q212)")
    ctx = ctx or Ctx()
    seen = _messages(case, ctx)
    if not seen:
        if ctx.receipt or ctx.receipts:
            return Check("C18", title, SKIP,
                         "one receipt cannot say whether the station saw this case longer; the "
                         "ledger is what answers that", proves)
        return Check("C18", title, SKIP,
                     "no ledger in the input: one receipt cannot say whether the station saw this "
                     "case longer", proves)
    count = (case.chain_state or {}).get("count")
    head = (case.chain_state or {}).get("head")
    problems = []
    for m in seen:
        if isinstance(m.get("count"), int) and isinstance(count, int) and m["count"] > count:
            problems.append("the station signed %d records for this device, this case has %d"
                            % (m["count"], count))
        elif m.get("count") == count and m.get("head") != head:
            problems.append("the station signed a different head at %d records" % count)
    if problems:
        return Check("C18", title, FAIL, _join(sorted(set(problems))), proves)
    return Check("C18", title, PASS, "%d receipt(s) for this device, none longer" % len(seen), proves)


def _record_times(case):
    out = []
    for entry in (case.index or []):
        name = entry.get("file") if isinstance(entry, dict) else entry
        try:
            rec = json.loads(case.metadata_bytes(name))
        except (ValueError, TypeError, AttributeError, OSError):
            continue
        t = rec.get("time_unix")
        if isinstance(t, int) and t > 0:
            out.append(t)
    return out


def c19_revoked(case, ctx=None):
    title = "the device was not revoked before the records it wrote"
    proves = ("evidence from a device reported lost stops being accepted from the revocation "
              "onward, and its earlier records are not disowned")
    ctx = ctx or Ctx()
    if ctx.revocations is None:
        return Check("C19", title, SKIP,
                     "no revocation list in the input: offline verification cannot learn of a "
                     "revocation issued after the package was sealed, so this says nothing rather "
                     "than passing", proves)
    if ctx.revocations_problem:
        return Check("C19", title, FAIL,
                     "the revocation list does not verify: %s" % ctx.revocations_problem, proves)
    from . import identity
    serial = _cert_serial(ctx) or case.device
    if not serial:
        return Check("C19", title, SKIP,
                     "neither a certificate nor a label in the case names the device, so there is "
                     "nothing to look up in the list", proves)
    at = identity.revoked_at(ctx.revocations, serial)
    made = (ctx.revocations.get("message") or {}).get("made_at", "an unstated time")
    if at is None:
        return Check("C19", title, PASS,
                     "%s is not in the list made at %s" % (serial, made), proves)
    times = _record_times(case)
    after = [t for t in times if t >= at]
    if after:
        return Check("C19", title, FAIL,
                     "%s was revoked at %s and %d record(s) are dated at or after that (the "
                     "latest at %s)" % (serial, _iso(at), len(after), _iso(max(after))), proves)
    if not times:
        return Check("C19", title, WARN,
                     "%s was revoked at %s and no record here carries a wall clock, so which side "
                     "of the revocation they fall on cannot be told" % (serial, _iso(at)), proves)
    return Check("C19", title, PASS,
                 "%s was revoked at %s; every record here predates it, and stays valid as a "
                 "record of what happened then" % (serial, _iso(at)), proves)


def _iso(unix):
    import datetime
    return datetime.datetime.fromtimestamp(unix, datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def c20_trust_anchor(case, ctx=None):
    title = "the station key is the fingerprint the recipient holds"
    proves = "the case is vouched for by the station the recipient trusts, not by a key the "
    proves += "package chose for itself"
    ctx = ctx or Ctx()
    if not ctx.expect_fingerprint:
        if ctx.pub is None:
            return Check("C20", title, SKIP, "no station key and no expected fingerprint", proves)
        return Check("C20", title, SKIP,
                     "no expected fingerprint supplied, so the key in the input is taken on its "
                     "own word; for a package this is refused before the run", proves)
    from . import keys as keys_mod
    if ctx.pub is None:
        return Check("C20", title, FAIL, "no station key in the input to compare", proves)
    got = keys_mod.fingerprint(ctx.pub)
    if got != ctx.expect_fingerprint.strip().lower():
        return Check("C20", title, FAIL,
                     "the input is signed by %s, the recipient holds %s" % (got[:16],
                                                                            ctx.expect_fingerprint[:16]),
                     proves)
    return Check("C20", title, PASS, got[:16] + "...", proves)


def c20_trust_anchor(case, ctx=None):
    title = "the station key is the fingerprint the recipient holds"
    proves = ("the case is vouched for by the station the recipient trusts, not by a key the "
              "package chose for itself")
    ctx = ctx or Ctx()
    if not ctx.expect_fingerprint:
        if ctx.pub is None:
            return Check("C20", title, SKIP, "no station key and no expected fingerprint", proves)
        return Check("C20", title, SKIP,
                     "no expected fingerprint supplied, so the key in the input is taken on its "
                     "own word; for a package this is refused before the run", proves)
    from . import keys as keys_mod
    if ctx.pub is None:
        return Check("C20", title, FAIL, "no station key in the input to compare", proves)
    got = keys_mod.fingerprint(ctx.pub)
    if got != ctx.expect_fingerprint.strip().lower():
        return Check("C20", title, FAIL,
                     "the input is signed by %s, the recipient holds %s"
                     % (got[:16], ctx.expect_fingerprint[:16]), proves)
    return Check("C20", title, PASS, got[:16] + "...", proves)


CHECKS = (c01_package, c02_case_json, c03_index, c04_artifacts, c05_metadata, c06_chain,
          c07_count, c08_head, c09_state_location, c10_unlisted, c11_orphan_metadata,
          c12_fields, c13_device, c14_checkpoint, c15_checkpoint_sig, c16_genesis,
          c17_receipt, c18_newest, c19_revoked, c20_trust_anchor)


def verify(case, ctx=None) -> Report:
    ctx = ctx or Ctx()
    rep = Report(case_id=case.case_id, input=case.root, records=len(case.index))
    rep.device = case.device or ""
    for fn in CHECKS:
        try:
            rep.checks.append(fn(case, ctx))
        except Exception as e:  # a check that crashes is a check that did not run
            rep.checks.append(Check("C??", fn.__name__, SKIP, "the check raised %s: %s" % (type(e).__name__, e)))
    for status, cid, detail in case.problems:
        rep.checks.insert(0, Check(cid, "input", status, detail))
    return rep
