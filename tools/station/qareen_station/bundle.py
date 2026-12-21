"""Read a `.qcase` export bundle: the container the device writes and the station checks.

Everything here is validation before anything is extracted. A bundle is a bundle
or it is not one: the structural rules in docs/BUNDLE.md are checked in full, and
a bundle that breaks one is refused with every problem listed, not degraded into a
case that verifies with a warning.

Nothing from a bundle is ever used as a path. Names are validated against the
device's own rule, must be unique, and are joined to a directory only after that.
"""
import hashlib
import json
import os
import struct
import tempfile

MAGIC = b"QEXP"
VERSION = 2
MAX_MANIFEST = 1 << 20
KINDS = ("case", "index", "chain_state", "checkpoint", "metadata", "capture")


class Problems(list):
    def add(self, msg):
        self.append(msg)
        return self


def parse(path):
    """Return (manifest, files, problems). files is [(kind, name, bytes)] in bundle order."""
    problems = Problems()
    try:
        with open(path, "rb") as f:
            blob = f.read()
    except OSError as e:
        problems.add("cannot read the bundle: %s" % e)
        return None, [], problems

    if len(blob) < 24 + 32:
        problems.add("the bundle is %d bytes, too short to be one" % len(blob))
        return None, [], problems
    if blob[:4] != MAGIC:
        problems.add("bytes 0-3: the magic is %r, not %r" % (blob[:4], MAGIC))
        return None, [], problems
    version, flags, reserved, mlen, count, plen = struct.unpack("<BBHIIQ", blob[4:24])
    if version == 1:
        problems.add("byte 4 (version): 1 was a pre-release format that never shipped; this "
                     "reader takes version %d only" % VERSION)
        return None, [], problems
    if version != VERSION:
        problems.add("byte 4 (version): %d; this reader takes version %d" % (version, VERSION))
        return None, [], problems
    if flags:
        problems.add("byte 5 (flags): %d; an unknown bit is refused" % flags)
    if reserved:
        problems.add("bytes 6-7 (reserved): %d, not 0" % reserved)
    if mlen > MAX_MANIFEST:
        problems.add("bytes 8-11 (manifest_len): %d, which is not a manifest" % mlen)
        return None, [], problems
    total = 24 + mlen + plen + 32
    if len(blob) != total:
        problems.add("the file is %d bytes; the header describes %d" % (len(blob), total))
        return None, [], problems
    if hashlib.sha256(blob[:-32]).digest() != blob[-32:]:
        problems.add("bytes %d-%d (trailing digest): it does not match the bytes before it"
                     % (len(blob) - 32, len(blob) - 1))
        return None, [], problems

    try:
        manifest = json.loads(blob[24:24 + mlen].decode("utf-8"))
    except (ValueError, UnicodeDecodeError) as e:
        problems.add("bytes 24-%d (manifest): not JSON: %s" % (24 + mlen - 1, e))
        return None, [], problems
    if not isinstance(manifest, dict):
        problems.add("the manifest is not an object")
        return None, [], problems
    if manifest.get("v") != VERSION:
        problems.add("the manifest says v%r" % (manifest.get("v"),))
    if manifest.get("kind") != "qareen-case-bundle":
        problems.add("the manifest kind is %r, not qareen-case-bundle" % (manifest.get("kind"),))

    entries = manifest.get("files")
    if not isinstance(entries, list):
        problems.add("the manifest has no files list")
        return None, [], problems
    if count != len(entries):
        problems.add("bytes 12-15 (file_count): %d, the manifest lists %d" % (count, len(entries)))
    if plen != sum(e.get("bytes", 0) for e in entries if isinstance(e, dict)):
        problems.add("bytes 16-23 (payload_len): %d, the entries sum to %d"
                     % (plen, sum(e.get("bytes", 0) for e in entries if isinstance(e, dict))))

    files, seen = [], set()
    at = 24 + mlen
    for i, e in enumerate(entries, start=1):
        if not isinstance(e, dict):
            problems.add("entry %d is not an object" % i)
            continue
        name, kind, size, sha = e.get("name"), e.get("kind"), e.get("bytes"), e.get("sha256")
        if not isinstance(name, str) or not _name_ok(name):
            problems.add("entry %d (payload at byte %d) names %r, which is not a plain file name"
                             % (i, at, name))
            continue
        if name in seen:
            problems.add("entry %d repeats the name %s" % (i, name))
        seen.add(name)
        if kind not in KINDS:
            problems.add("entry %d (%s) has kind %r" % (i, name, kind))
        if not isinstance(size, int) or size < 0:
            problems.add("entry %d (%s) has bytes %r" % (i, name, size))
            continue
        if not isinstance(sha, str) or len(sha) != 64:
            problems.add("entry %d (%s) has no 64-hex sha256" % (i, name))
        payload = blob[at:at + size]
        at += size
        if len(payload) != size:
            problems.add("entry %d (%s) at byte %d is shorter than its bytes field" % (i, name, at))
            continue
        if isinstance(sha, str) and hashlib.sha256(payload).hexdigest() != sha:
            problems.add("entry %d (%s) at bytes %d-%d does not hash to its sha256"
                             % (i, name, at - size, at - 1))
        files.append((kind, name, payload))

    if at != 24 + mlen + plen:
        problems.add("bytes 16-23 (payload_len): the entries take %d bytes, the header says %d"
                     % (at - 24 - mlen, plen))

    _structure(manifest, files, problems)
    return manifest, files, problems


def _name_ok(n):
    from .caseread import name_ok
    return name_ok(n)


def _structure(manifest, files, problems):
    """The file set has to be exactly the set the index describes, in both directions."""
    by_kind = {}
    for kind, name, payload in files:
        by_kind.setdefault(kind, []).append((name, payload))

    for kind, want_name in (("case", "case.json"), ("index", "index.jsonl")):
        got = by_kind.get(kind, [])
        if len(got) != 1:
            problems.add("expected exactly one %s entry, found %d" % (kind, len(got)))
        elif got[0][0] != want_name:
            problems.add("the %s entry is named %r, not %r" % (kind, got[0][0], want_name))

    case_name = manifest.get("case")
    states = by_kind.get("chain_state", [])
    if len(states) != 1:
        problems.add("expected exactly one chain_state entry, found %d: without it the count and "
                     "the head have nothing to be compared against" % len(states))
    elif case_name and states[0][0] != str(case_name) + ".json":
        problems.add("the chain_state entry is named %r, not %r"
                     % (states[0][0], str(case_name) + ".json"))
    else:
        try:
            state = json.loads(states[0][1].decode("utf-8"))
        except (ValueError, UnicodeDecodeError):
            problems.add("the chain state is not JSON")
        else:
            if state.get("count") != manifest.get("count"):
                problems.add("the chain state says %r records, the manifest says %r"
                             % (state.get("count"), manifest.get("count")))
            if state.get("head") != manifest.get("head"):
                problems.add("the chain state's head is not the manifest's head")

    if len(by_kind.get("checkpoint", [])) > 1:
        problems.add("more than one checkpoint entry")
    elif by_kind.get("checkpoint") and by_kind["checkpoint"][0][0] != "chain.sig":
        problems.add("the checkpoint entry is named %r, not chain.sig" % by_kind["checkpoint"][0][0])

    index = by_kind.get("index")
    if not index:
        return
    names = []
    for line in index[0][1].decode("utf-8", "replace").splitlines():
        if not line.strip():
            continue
        try:
            names.append(json.loads(line).get("file"))
        except ValueError:
            problems.add("the index does not parse")
            return
    meta_names = sorted(n for n, _ in by_kind.get("metadata", []))
    cap_names = sorted(n for n, _ in by_kind.get("capture", []))
    want = sorted(n for n in names if isinstance(n, str))
    # The device writes a metadata file as the index name with .json on the end, so a
    # record whose index name already ends in .json lands as <name>.json.json. The
    # bundle carries that name as the device wrote it; see docs/BUNDLE.md.
    want_meta = sorted(n + ".json" for n in want)
    if meta_names != want_meta:
        missing = [n for n in want_meta if n not in meta_names]
        extra = [n for n in meta_names if n not in want_meta]
        if missing:
            problems.add("the index names %d record(s) with no metadata entry: %s"
                         % (len(missing), ", ".join(missing[:3])))
        if extra:
            problems.add("%d metadata entr(ies) no index line names: %s"
                         % (len(extra), ", ".join(extra[:3])))
    if cap_names != want:
        missing = [n for n in want if n not in cap_names]
        extra = [n for n in cap_names if n not in want]
        if missing:
            problems.add("the index names %d record(s) with no capture entry: %s"
                         % (len(missing), ", ".join(missing[:3])))
        if extra:
            problems.add("%d capture entr(ies) no index line names: %s"
                         % (len(extra), ", ".join(extra[:3])))

    case_entry = by_kind.get("case")
    if case_entry:
        try:
            case_json = json.loads(case_entry[0][1].decode("utf-8"))
        except (ValueError, UnicodeDecodeError):
            problems.add("case.json is not JSON")
        else:
            if case_name and case_json.get("case") != case_name:
                problems.add("case.json names %r, the manifest says %r"
                             % (case_json.get("case"), case_name))


def extract(files, manifest, into=None):
    """Lay the bundle out as the device's own case tree and return the root."""
    root = into or tempfile.mkdtemp(prefix="qcase-")
    case_id = str(manifest.get("case") or "case")
    from .caseread import name_ok
    if not name_ok(case_id):
        # parse() refuses this through the chain_state name, which is checked against
        # <case>.json; this is the second lock on the same door, because the case id is
        # the one manifest value that becomes a path here.
        raise ValueError("the case id %r is not a plain name; nothing from a bundle is "
                         "used as a path" % case_id)
    case_dir = os.path.join(root, "cases", case_id)
    for sub in ("", "captures", "metadata"):
        os.makedirs(os.path.join(case_dir, sub), exist_ok=True)
    os.makedirs(os.path.join(root, "chain"), exist_ok=True)
    for kind, name, payload in files:
        if kind == "case":
            path = os.path.join(case_dir, "case.json")
        elif kind == "index":
            path = os.path.join(case_dir, "index.jsonl")
        elif kind == "chain_state":
            path = os.path.join(root, "chain", case_id + ".json")
        elif kind == "checkpoint":
            path = os.path.join(case_dir, "chain.sig")
        elif kind == "metadata":
            path = os.path.join(case_dir, "metadata", name)
        else:
            path = os.path.join(case_dir, "captures", name)
        with open(path, "wb") as f:
            f.write(payload)
    if manifest.get("device"):
        with open(os.path.join(root, "device.txt"), "w") as f:
            f.write(str(manifest["device"]) + "\n")
    return root


def write_bundle(path, case, device=None, created_unix=1767225600, time_source="sntp"):
    """Write a bundle from a case directory. A fixture builder for the station's own
    tests until the firmware can produce one; it is not used on a device's output."""
    from .canon import case_files
    files = [(kind, name, data) for kind, name, data in case_files(case) if data is not None]
    entries, payloads = [], []
    for kind, name, data in files:
        entries.append({"name": name, "kind": kind, "bytes": len(data),
                        "sha256": hashlib.sha256(data).hexdigest()})
        payloads.append(data)
    manifest = {
        "v": VERSION,
        "kind": "qareen-case-bundle",
        "case": case.case_id,
        "device": device or case.device or None,
        "count": (case.chain_state or {}).get("count"),
        "head": (case.chain_state or {}).get("head"),
        "created_unix": created_unix,
        "time_source": time_source,
        "files": entries,
    }
    body = json.dumps(manifest, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    payload = b"".join(payloads)
    head = MAGIC + struct.pack("<BBHIIQ", VERSION, 0, 0, len(body), len(entries), len(payload)) + body + payload
    with open(path, "wb") as f:
        f.write(head + hashlib.sha256(head).digest())
    return path
