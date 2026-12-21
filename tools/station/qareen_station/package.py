"""A case package: one file a stranger can verify, with the trust anchor made unavoidable.

A package holds the bundle, every receipt the station signed for that case, the
station's public key and a written report. It is a zip, so a person can open it and
read it, and every member is hashed in a manifest so the verifier knows it read the
same bytes the station wrote.

What a package cannot do is establish its own trust. The key inside it is only a key;
the value that makes it the right key is the fingerprint the recipient obtained out
of band, from the provisioning record or the label. So verification of a package
requires that fingerprint and refuses to run without it. A package whose
verification can succeed with nothing but the package proves that it is internally
consistent, which is exactly what the device already proves and exactly what is not
enough.
"""
import hashlib
import json
import os
import zipfile

from . import keys
from .bundle import MAGIC as BUNDLE_MAGIC
from .caseread import name_ok
from .canon import canon

KIND = "qareen-case-package"
VERSION = 2
_FIXED_TIME = (2026, 1, 1, 0, 0, 0)


def _sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def build(bundle_path, receipt_paths, pub_path, out_path, created_at="2026-01-01T00:00:00Z"):
    """Write a package and return its manifest."""
    pub = keys.load_public(pub_path)
    fp = keys.fingerprint(pub)
    members = [("case.qcase", bundle_path), ("station.pub.pem", pub_path)]
    receipts = []
    for p in receipt_paths:
        name = "receipts/%s" % os.path.basename(p)
        receipts.append(name)
        members.append((name, p))
    if not receipts:
        raise ValueError("a package with no receipt is a case with nothing said about it")

    files = [{"name": n, "sha256": _sha(src), "bytes": os.path.getsize(src)}
             for n, src in members]
    manifest = {
        "v": VERSION,
        "kind": KIND,
        "created_at": created_at,
        "station_fingerprint": fp,
        "bundle": "case.qcase",
        "bundle_sha256": _sha(bundle_path),
        "station_pub": "station.pub.pem",
        "receipts": receipts,
        "files": files,
    }
    body = canon(manifest)

    with zipfile.ZipFile(out_path, "w", zipfile.ZIP_DEFLATED) as z:
        def add(name, data):
            info = zipfile.ZipInfo(name, date_time=_FIXED_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, data)
        add("manifest.json", body)
        for name, src in members:
            with open(src, "rb") as f:
                add(name, f.read())
    return manifest


def member_ok(name):
    """A package member is a relative path of plain names, or it is refused.

    A package is the one artifact this tool accepts from a stranger, and a member
    name is the only thing in it that decides where bytes land. The rule is the
    bundle reader's rule, applied to every component: 1..64 bytes of [A-Za-z0-9._-],
    no "..", nothing absolute, no backslash.
    """
    if not isinstance(name, str) or not name or name.startswith("/") or "\\" in name:
        return False
    return all(name_ok(part) for part in name.split("/"))


def open_package(path, into=None):
    """Extract a package and check it against its own manifest.

    Returns (dir, manifest, problems). The manifest's hashes are checked here, which
    is what makes the rest of the run meaningful: every later check reads bytes this
    function has already compared with what the station wrote.
    """
    import tempfile
    problems = []
    root = into or tempfile.mkdtemp(prefix="qpkg-")
    try:
        with zipfile.ZipFile(path) as z:
            names = z.namelist()
            if "manifest.json" not in names:
                return root, None, ["the package has no manifest.json"]
            manifest = json.loads(z.read("manifest.json").decode("utf-8"))
            if manifest.get("kind") != KIND:
                problems.append("not a %s: kind is %r" % (KIND, manifest.get("kind")))
            if manifest.get("v") != VERSION:
                problems.append("package version %r; this reader takes %d"
                                % (manifest.get("v"), VERSION))
            listed = {f["name"] for f in manifest.get("files", []) if "name" in f}
            for name in names:
                if name == "manifest.json":
                    continue
                if not member_ok(name):
                    problems.append("the package holds %r, which is not a plain file name: nothing "
                                    "from a package is ever used as a path" % name)
                if name not in listed:
                    problems.append("the package holds %s, which its manifest does not list" % name)
            for f in manifest.get("files", []):
                name = f.get("name", "")
                if not member_ok(name):
                    problems.append("the manifest names %r, which is not a plain file name: "
                                    "nothing from a package is ever used as a path" % name)
                    continue
                if name not in names:
                    problems.append("the manifest lists %s, the package does not hold it" % name)
                    continue
                if problems:
                    # A name rule that has already failed is a reason to write nothing at all,
                    # not to write the members that happened to pass.
                    continue
                data = z.read(name)
                if hashlib.sha256(data).hexdigest() != f.get("sha256"):
                    problems.append("%s does not hash to its manifest entry" % name)
                target = os.path.join(root, name)
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with open(target, "wb") as out:
                    out.write(data)
    except zipfile.BadZipFile:
        return root, None, ["the package is not a zip file"]
    return root, manifest, problems


def receipt_paths(root, manifest):
    return [os.path.join(root, n) for n in manifest.get("receipts", [])]


def sniff(path):
    """What a path is: a case directory, a bundle, or a package."""
    if not os.path.exists(path):
        return "unknown"
    if os.path.isdir(path):
        return "directory"
    with open(path, "rb") as f:
        head = f.read(4)
    if head == BUNDLE_MAGIC:
        return "bundle"
    if head[:2] == b"PK":
        return "package"
    return "unknown"
