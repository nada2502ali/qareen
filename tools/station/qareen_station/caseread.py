"""Read a case as the device wrote it.

Layout on the device (hb_evidence.c):

    <root>/cases/<case>/case.json
    <root>/cases/<case>/index.jsonl
    <root>/cases/<case>/captures/<stem>-<16 hex>.json     the artifacts
    <root>/cases/<case>/metadata/<same name>.json         the chained records
    <root>/cases/<case>/chain.sig                         device checkpoint, if any
    <root>/chain/<case>.json                              the chain state (post Q207)
    <root>/cases/<case>/chain.json                        the chain state (pre Q207, legacy)

Nothing here raises on bad input. A verifier that stops at the first problem
cannot tell a person what else was wrong with the case, so every problem is
recorded and the checks that need the missing piece report themselves as not run.
"""
import json
import os
import re
from dataclasses import dataclass, field

# Mirrors hb_store_name_ok() in hb_store.c: 1..64 bytes, [A-Za-z0-9._-], no "..",
# no separators. The station applies the device's rule so a name the device would
# refuse is never followed into a path.
_NAME_OK = re.compile(r"^[A-Za-z0-9._-]{1,64}$")


def name_ok(n: str) -> bool:
    return bool(n) and _NAME_OK.match(n) is not None and ".." not in n


@dataclass
class Case:
    root: str
    case_id: str = ""
    case_dir: str = ""
    case_json: dict | None = None
    index: list = field(default_factory=list)
    index_problem: str = ""
    chain_state: dict | None = None
    chain_state_path: str = ""
    chain_state_legacy: bool = False
    chain_sig: bytes | None = None
    device: str = ""
    problems: list = field(default_factory=list)

    def artifact_path(self, name: str) -> str:
        return os.path.join(self.case_dir, "captures", name)

    def metadata_path(self, name: str) -> str:
        return os.path.join(self.case_dir, "metadata", name + ".json")

    def metadata_bytes(self, name: str):
        p = self.metadata_path(name)
        try:
            with open(p, "rb") as f:
                return f.read()
        except OSError:
            return None

    def artifact_bytes(self, name: str):
        p = self.artifact_path(name)
        try:
            with open(p, "rb") as f:
                return f.read()
        except OSError:
            return None


def _read_json(path: str):
    try:
        with open(path, "rb") as f:
            return json.loads(f.read().decode("utf-8", "replace")), ""
    except FileNotFoundError:
        return None, "no file at %s" % path
    except (ValueError, UnicodeDecodeError) as e:
        return None, "%s is not JSON (%s)" % (path, e)


def load_case(path: str, case_id: str = "") -> Case:
    """Load a case from a root directory (holding cases/ and chain/) or from a case directory."""
    root = os.path.abspath(path)
    c = Case(root=root)
    if not os.path.isdir(root):
        c.problems.append(("fail", "C00", "no directory at %s" % root))
        return c

    if os.path.isdir(os.path.join(root, "cases")):
        names = sorted(
            d for d in os.listdir(os.path.join(root, "cases"))
            if os.path.isdir(os.path.join(root, "cases", d))
        )
        if case_id:
            if case_id not in names:
                c.problems.append(("fail", "C02", "no case directory %r under %s/cases" % (case_id, root)))
                return c
            c.case_id = case_id
        elif len(names) == 1:
            c.case_id = names[0]
        elif not names:
            c.problems.append(("fail", "C02", "no case directory under %s/cases" % root))
            return c
        else:
            c.problems.append(("fail", "C02", "%s/cases holds %d cases; name one with --case (%s)"
                               % (root, len(names), ", ".join(names))))
            return c
        c.case_dir = os.path.join(root, "cases", c.case_id)
    elif os.path.isfile(os.path.join(root, "case.json")):
        # Given the case directory itself. The chain state lives beside cases/.
        c.case_dir = root
        c.case_id = os.path.basename(root)
        root = os.path.dirname(os.path.dirname(root))
        c.root = root
    else:
        c.problems.append(("fail", "C02", "%s holds neither cases/ nor case.json" % root))
        return c

    c.case_json, why = _read_json(os.path.join(c.case_dir, "case.json"))
    if c.case_json is None:
        c.problems.append(("fail", "C02", why))

    idx_path = os.path.join(c.case_dir, "index.jsonl")
    try:
        with open(idx_path, "rb") as f:
            raw = f.read().decode("utf-8", "replace")
    except OSError:
        c.index_problem = "no index.jsonl in %s" % c.case_dir
    else:
        for lineno, line in enumerate(raw.splitlines(), start=1):
            if not line.strip():
                continue
            try:
                obj = json.loads(line)
            except ValueError as e:
                c.index_problem = "index line %d is not JSON (%s)" % (lineno, e)
                break
            if not isinstance(obj, dict):
                c.index_problem = "index line %d is not an object" % lineno
                break
            c.index.append(obj)

    new_state = os.path.join(root, "chain", c.case_id + ".json")
    legacy_state = os.path.join(c.case_dir, "chain.json")
    for p, legacy in ((new_state, False), (legacy_state, True)):
        st, why = _read_json(p)
        if st is not None:
            c.chain_state, c.chain_state_path, c.chain_state_legacy = st, p, legacy
            break

    # A device id supplied with the case rather than read from it. Nothing in the
    # device's own case.json names the device (Q139), so the station takes it from
    # the operator or, for a test, from a plain text file beside cases/.
    if isinstance(c.case_json, dict) and c.case_json.get("device"):
        c.device = str(c.case_json["device"])
    else:
        try:
            with open(os.path.join(root, "device.txt"), "r") as f:
                c.device = f.read().strip()
        except OSError:
            c.device = ""

    sig_path = os.path.join(c.case_dir, "chain.sig")
    try:
        with open(sig_path, "rb") as f:
            c.chain_sig = f.read()
    except OSError:
        c.chain_sig = None

    return c
