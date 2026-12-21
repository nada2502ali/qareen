"""Command line: verify a case, take a receipt for it, keep the ledger.

Every command that reads a key or writes a record says what it did on stdout and
returns an exit status a script can act on. The passphrase is never taken from the
command line, where it would sit in the process list and in a shell history.
"""
import argparse
import json
import os
import sys
import tempfile

from . import bundle as bundle_mod
from . import identity
from . import keys
from . import package as pkg_mod
from . import ledger as ledger_mod
from . import receipt as receipt_mod
from .canon import case_digest
from .caseread import load_case
from .checks import Ctx, VERDICT_FAIL, verify
from .fixtures import build_case
from .report import render_json, render_text


def _passphrase(args):
    path = getattr(args, "passphrase_file", None)
    if path:
        with open(path, "rb") as f:
            return f.read().strip()
    env = os.environ.get("QAREEN_STATION_PASSPHRASE")
    if env:
        return env.encode()
    sys.stderr.write("no passphrase: set QAREEN_STATION_PASSPHRASE or pass --passphrase-file\n")
    raise SystemExit(2)


def _prepare_bundle(path):
    """Parse and lay out a bundle. Returns (root, problems, detail)."""
    manifest, files, problems = bundle_mod.parse(path)
    root = tempfile.mkdtemp(prefix="qbundle-")
    if problems:
        return root, problems, "", manifest
    bundle_mod.extract(files, manifest, root)
    detail = "QEXP v%s, %d file(s), %d records" % (manifest.get("v"), len(files),
                                                   manifest.get("count"))
    return root, [], detail, manifest


def _prepare(args, ctx):
    """Resolve whatever the path is into a root the checks can read."""
    kind = pkg_mod.sniff(args.path)
    if kind == "directory":
        return args.path, [], ""
    if kind == "bundle":
        ctx.container = "bundle"
        root, problems, detail, manifest = _prepare_bundle(args.path)
        ctx.bundle_device = (manifest or {}).get("device") or ""
        return root, problems, detail
    if kind == "package":
        ctx.container = "package"
        root, manifest, problems = pkg_mod.open_package(args.path)
        if not manifest:
            return root, problems, ""
        detail = ("package v%s, %d member(s) hashed"
                  % (manifest.get("v"), len(manifest.get("files", []))))
        pub_rel = manifest.get("station_pub") or "station.pub.pem"
        ctx.pub_path = os.path.join(root, pub_rel)
        if os.path.exists(ctx.pub_path):
            ctx.pub = keys.load_public(ctx.pub_path)
        else:
            problems.append("the package names %s as its station key and does not hold it" % pub_rel)
        for rp in pkg_mod.receipt_paths(root, manifest):
            if os.path.exists(rp):
                ctx.receipts.append(receipt_mod.load(rp))
        inner = os.path.join(root, manifest.get("bundle") or "case.qcase")
        if not os.path.exists(inner):
            problems.append("the package holds no bundle")
            return root, problems, detail
        inner_root, inner_problems, inner_detail, inner_manifest = _prepare_bundle(inner)
        ctx.bundle_device = (inner_manifest or {}).get("device") or ""
        problems.extend(inner_problems)
        return inner_root, problems, detail + ", " + inner_detail
    if not os.path.exists(args.path):
        return args.path, ["no such file or directory: %s" % args.path], ""
    if os.path.isfile(args.path):
        # Something that is not one of the shapes: read it as a bundle anyway, so the
        # refusal names the byte and the field instead of saying it is not a case.
        ctx.container = "bundle"
        root, problems, detail, manifest = _prepare_bundle(args.path)
        ctx.bundle_device = (manifest or {}).get("device") or ""
        return root, problems, detail
    return args.path, ["not a case directory, a .qcase bundle or a package"], ""


def _ctx(args):
    ctx = Ctx()
    if getattr(args, "ledger", None):
        ctx.ledger_path = args.ledger
        ctx.ledger = ledger_mod.load(args.ledger)
    if getattr(args, "pub", None):
        ctx.pub_path = args.pub
        ctx.pub = keys.load_public(args.pub)
    if getattr(args, "ckpt_pub", ""):
        ctx.ckpt_pub_path = args.ckpt_pub
        ctx.ckpt_pub = keys.load_public(args.ckpt_pub)
    if getattr(args, "receipt", None):
        ctx.receipt = receipt_mod.load(args.receipt)
    prov = getattr(args, "provision", "")
    if prov:
        ctx.provision = identity.load(prov)
        if ctx.pub is not None:
            ctx.provision_problem = identity.check(ctx.provision, ctx.pub,
                                                   identity.KIND_PROVISION)
    cert = getattr(args, "device_cert", "")
    if cert:
        ctx.device_cert = identity.load(cert)
        if ctx.pub is not None:
            why = identity.check(ctx.device_cert, ctx.pub, identity.KIND_CERT)
            ctx.device_cert_problem = why
    rev = getattr(args, "revocations", "")
    if rev:
        ctx.revocations = identity.load(rev)
        if ctx.pub is not None:
            ctx.revocations_problem = identity.check(ctx.revocations, ctx.pub,
                                                     identity.KIND_REVOCATIONS)
    return ctx


def main(argv=None):
    ap = argparse.ArgumentParser(prog="qareen-station",
                                 description="Verify a Qareen evidence case, and countersign one.")
    sub = ap.add_subparsers(dest="cmd", required=True)

    v = sub.add_parser("verify", help="verify a case directory")
    v.add_argument("path")
    v.add_argument("--case", default="", help="case id, when the root holds more than one")
    v.add_argument("--ledger", default="", help="the station's ledger, to check receipts against")
    v.add_argument("--pub", default="", help="the station's public key")
    v.add_argument("--receipt", default="", help="a single receipt travelling with the case")
    v.add_argument("--provision", default="",
                   help="the provisioning record for this unit, to check against the certificate")
    v.add_argument("--ckpt-pub", default="",
                   help="the station's RSA-3072 checkpoint key, to check the head signature")
    v.add_argument("--device-cert", default="", help="the certificate binding the label to a key")
    v.add_argument("--revocations", default="", help="a signed revocation list")
    v.add_argument("--expect-fingerprint", default="",
                   help="the station key fingerprint obtained out of band; required for a package")
    v.add_argument("--json", action="store_true")
    v.add_argument("--strict", action="store_true", help="a check that could not run is a failure")
    v.add_argument("--verbose", action="store_true", help="say what each pass proves")

    k = sub.add_parser("keygen", help="make the station's signing key")
    k.add_argument("--out", required=True, help="directory for station.key.pem and station.pub.pem")
    k.add_argument("--passphrase-file", default="")

    c = sub.add_parser("checkpoint", help="verify a case and countersign it into the ledger")
    c.add_argument("path")
    c.add_argument("--case", default="")
    c.add_argument("--device", default="", help="device id, when the case does not carry one")
    c.add_argument("--key", required=True, help="the station's private key")
    c.add_argument("--ledger", required=True)
    c.add_argument("--pub", default="", help="the station's public key, to check the ledger first")
    c.add_argument("--out", default="", help="where to write the receipt")
    c.add_argument("--taken-unix", type=int, default=None)
    c.add_argument("--passphrase-file", default="")
    c.add_argument("--strict", action="store_true")

    p = sub.add_parser("package", help="assemble the one file a third party verifies")
    p.add_argument("path", help="the case bundle (.qcase)")
    p.add_argument("--ledger", required=True, help="the station's ledger, for the receipts")
    p.add_argument("--pub", required=True, help="the station's public key")
    p.add_argument("--out", required=True, help="the package to write")
    p.add_argument("--created-at", default="")

    pv = sub.add_parser("provision", help="record a provisioning ceremony, or make a challenge")
    pv.add_argument("--new-challenge", default="", help="write 32 random bytes here and stop")
    pv.add_argument("--serial", default="")
    pv.add_argument("--device-pub", default="", help="the device's public key, PEM")
    pv.add_argument("--key-id", type=int, default=2)
    pv.add_argument("--algorithm", default="rsa-pss-sha256")
    pv.add_argument("--challenge-file", default="")
    pv.add_argument("--challenge-sig-file", default="")
    pv.add_argument("--readback-sha256", default="",
                    help="sha256 of the key block the device reported back; required")
    pv.add_argument("--key", default="", help="the station's private key")
    pv.add_argument("--ledger", default="")
    pv.add_argument("--out", default="", help="where to write the provisioning record")
    pv.add_argument("--issued-unix", type=int, default=None)
    pv.add_argument("--passphrase-file", default="")

    dc = sub.add_parser("device-cert", help="issue the certificate a verifier holds")
    dc.add_argument("--record", required=True)
    dc.add_argument("--key", required=True)
    dc.add_argument("--out", required=True)
    dc.add_argument("--issued-unix", type=int, default=None)
    dc.add_argument("--passphrase-file", default="")

    rv = sub.add_parser("revoke", help="revoke a device's certificate from a date")
    rv.add_argument("--serial", required=True)
    rv.add_argument("--at-unix", type=int, required=True)
    rv.add_argument("--reason", default="")
    rv.add_argument("--key", required=True)
    rv.add_argument("--ledger", required=True)
    rv.add_argument("--passphrase-file", default="")

    rs = sub.add_parser("revocations", help="export the signed list a verifier is handed")
    rssub = rs.add_subparsers(dest="rsub", required=True)
    rse = rssub.add_parser("export", help="write the list")
    rse.add_argument("--ledger", required=True)
    rse.add_argument("--key", required=True)
    rse.add_argument("--out", required=True)
    rse.add_argument("--made-unix", type=int, default=None)
    rse.add_argument("--passphrase-file", default="")

    dk = sub.add_parser("device-keygen", help="an RSA-3072 key standing in for a device's")
    dk.add_argument("--out", required=True)
    dk.add_argument("--passphrase-file", default="")

    lv = sub.add_parser("ledger", help="inspect the ledger")
    lvsub = lv.add_subparsers(dest="lcmd", required=True)
    lvv = lvsub.add_parser("verify", help="check the chain and every receipt in it")
    lvv.add_argument("--ledger", required=True)
    lvv.add_argument("--pub", required=True)
    lvs = lvsub.add_parser("list", help="print one line per receipt")
    lvs.add_argument("--ledger", required=True)

    f = sub.add_parser("fixture", help="write a case in the device's layout, for testing")
    f.add_argument("path")
    f.add_argument("--case", default="CASE-9001")
    f.add_argument("--records", type=int, default=3)
    f.add_argument("--device", default="", help="a device id, when a test needs one")
    f.add_argument("--monotonic", action="store_true", help="records carry no wall clock")
    f.add_argument("--device-key", default="",
                   help="a directory from device-keygen: signs the head, as a provisioned device will")
    f.add_argument("--key-id", type=int, default=2)
    f.add_argument("--bundle", default="",
                   help="also write a .qcase bundle, as the device's export will (a fixture)")
    f.add_argument("--legacy-state", action="store_true",
                   help="put the chain state inside the case directory, as pre-Q207 cards did")

    args = ap.parse_args(argv)

    if args.cmd == "fixture":
        payloads = [("record %d\n" % i).encode() for i in range(1, args.records + 1)]
        names = ["rec%d.txt" % i for i in range(1, args.records + 1)]
        head = build_case(args.path, case_id=args.case, payloads=list(zip(payloads, names)),
                          time_source="monotonic-only" if args.monotonic else "sntp",
                          legacy_state=args.legacy_state, device=args.device or None)
        print("wrote %s/cases/%s, %d records, head %s" % (args.path, args.case, args.records, head.hex()))
        if args.device_key:
            from . import qrck1
            dk = keys.load_private(os.path.join(args.device_key, "device.key.pem"),
                                   _passphrase(args))
            p = os.path.join(args.path, "cases", args.case, "chain.sig")
            with open(p, "wb") as f:
                f.write(qrck1.build(head, dk, args.key_id))
            print("wrote %s (QRCK v1, key id %d, signed by the fixture checkpoint key)"
                  % (p, args.key_id))
        if args.bundle:
            from .bundle import write_bundle
            write_bundle(args.bundle, load_case(args.path), device=args.device or None,
                         time_source="monotonic-only" if args.monotonic else "sntp")
            print("wrote %s (QEXP v2, a fixture standing in for the device's export)"
                  % args.bundle)
        return 0

    if args.cmd == "provision":
        if args.new_challenge:
            ch = os.urandom(32)
            with open(args.new_challenge, "wb") as f:
                f.write(ch)
            print("wrote 32 random bytes to %s" % args.new_challenge)
            print("challenge %s" % ch.hex())
            print("send these bytes to the device; it returns its signature over them")
            return 0
        if not (args.serial and args.device_pub and args.challenge_file and args.challenge_sig_file
                and args.key and args.out):
            sys.stderr.write("provision needs --serial --device-pub --challenge-file "
                             "--challenge-sig-file --key --out\n")
            return 2
        if not args.readback_sha256:
            sys.stderr.write("refusing to write a provisioning record with no readback: the record "
                             "is what binds a key to a unit, and a record that does not say what "
                             "the device reported about its own key block binds nothing\n")
            return 1
        rb = args.readback_sha256.strip().lower()
        if len(rb) != 64 or any(ch not in "0123456789abcdef" for ch in rb):
            sys.stderr.write("--readback-sha256 takes 64 hex characters, not %r\n" % args.readback_sha256)
            return 1
        key = keys.load_private(args.key, _passphrase(args))
        pub = keys.load_public(args.device_pub)
        challenge = open(args.challenge_file, "rb").read()
        sig = open(args.challenge_sig_file, "rb").read()
        issued = args.issued_unix if args.issued_unix is not None else int(__import__("time").time())
        try:
            rec = identity.provision(args.serial, pub, args.key_id, args.algorithm,
                                     challenge, sig, args.readback_sha256 or None, issued, key)
        except ValueError as e:
            sys.stderr.write("refusing to write a provisioning record: %s\n" % e)
            return 1
        with open(args.out, "w") as f:
            json.dump(rec, f, indent=2, sort_keys=True)
        if args.ledger:
            entry = ledger_mod.append(args.ledger, rec)
            print("ledger   %s, entry %d" % (args.ledger, entry["seq"]))
        print("provisioned %s under key id %d (%s)" % (args.serial, args.key_id, args.algorithm))
        print("record   %s" % args.out)
        if not args.readback_sha256:
            print("no readback: this record says the station did not read the device's key block "
                  "back, and a verifier will see that")
        return 0

    if args.cmd == "device-cert":
        key = keys.load_private(args.key, _passphrase(args))
        rec = identity.load(args.record)
        issued = args.issued_unix if args.issued_unix is not None else int(__import__("time").time())
        try:
            cert = identity.certificate(rec, issued, key)
        except ValueError as e:
            sys.stderr.write("refusing to issue a certificate: %s\n" % e)
            return 1
        with open(args.out, "w") as f:
            json.dump(cert, f, indent=2, sort_keys=True)
        print("certificate %s" % args.out)
        print("serial      %s, key id %s, %s" % (cert["message"]["serial"],
                                                 cert["message"]["device_key_id"],
                                                 cert["message"]["algorithm"]))
        return 0

    if args.cmd == "revoke":
        key = keys.load_private(args.key, _passphrase(args))
        e = identity.revoke(args.serial, args.at_unix, args.reason, key)
        entry = ledger_mod.append(args.ledger, e)
        print("revoked  %s from %s, signed with the station key" % (args.serial,
                                                                   e["message"]["at"]))
        print("ledger   %s, entry %d" % (args.ledger, entry["seq"]))
        print("a verifier learns of this only from an exported list; nothing is pushed")
        return 0

    if args.cmd == "revocations":
        key = keys.load_private(args.key, _passphrase(args))
        problems = ledger_mod.verify(args.ledger, key.public_key())
        if problems:
            sys.stderr.write("refusing to sign a list out of a ledger that does not verify:\n")
            for why in problems:
                sys.stderr.write("  %s\n" % why)
            sys.stderr.write("a list signed over a forged or unsigned revocation is the station "
                             "vouching for something it never issued\n")
            return 1
        entries = [e["receipt"]["message"] for e in ledger_mod.load(args.ledger)
                   if ((e.get("receipt") or {}).get("message") or {}).get("kind")
                   == identity.KIND_REVOCATION]
        made = args.made_unix if args.made_unix is not None else int(__import__("time").time())
        lst = identity.revocation_list(entries, made, key)
        with open(args.out, "w") as f:
            json.dump(lst, f, indent=2, sort_keys=True)
        print("list     %s" % args.out)
        print("%d revocation(s), made %s" % (len(entries), lst["message"]["made_at"]))
        print("hand this to a verifier with --revocations; an offline package cannot learn of a "
              "revocation issued after it was sealed")
        return 0

    if args.cmd == "device-keygen":
        from cryptography.hazmat.primitives import serialization
        from cryptography.hazmat.primitives.asymmetric import rsa
        os.makedirs(args.out, exist_ok=True)
        priv_p = os.path.join(args.out, "device.key.pem")
        pub_p = os.path.join(args.out, "device.pub.pem")
        if os.path.exists(priv_p):
            sys.stderr.write("refusing to overwrite %s\n" % priv_p)
            return 2
        k = rsa.generate_private_key(public_exponent=65537, key_size=3072)
        with open(priv_p, "wb") as f:
            f.write(k.private_bytes(serialization.Encoding.PEM,
                                    serialization.PrivateFormat.PKCS8,
                                    serialization.BestAvailableEncryption(_passphrase(args))))
        os.chmod(priv_p, 0o600)
        with open(pub_p, "wb") as f:
            f.write(keys.public_bytes(k.public_key()))
        print("wrote %s (0600) and %s, RSA-3072, a fixture standing in for a provisioned device"
              % (priv_p, pub_p))
        return 0

    if args.cmd == "package":
        manifest, files, problems = bundle_mod.parse(args.path)
        if problems:
            sys.stderr.write("refusing to package a bundle that does not parse:\n")
            for x in problems:
                sys.stderr.write("  %s\n" % x)
            return 1
        device = manifest.get("device") or ""
        case_id = manifest.get("case") or ""
        entries = ledger_mod.entries_for_device(ledger_mod.load(args.ledger), device, case_id)
        if not entries:
            sys.stderr.write("the ledger holds no receipt for %s / %s: a package with nothing "
                             "said about it proves nothing\n" % (device or "-", case_id or "-"))
            return 1
        tmp = tempfile.mkdtemp(prefix="qrcpt-")
        paths = []
        for e in sorted(entries, key=lambda e: e.get("seq", 0)):
            m = (e.get("receipt") or {}).get("message") or {}
            name = "%s-%s-%04d.json" % (m.get("device") or "device", m.get("case") or "case",
                                        m.get("count") or 0)
            fp = os.path.join(tmp, name)
            with open(fp, "w") as f:
                json.dump(e["receipt"], f, indent=2, sort_keys=True)
            paths.append(fp)
        created = args.created_at or __import__("time").strftime("%Y-%m-%dT%H:%M:%SZ",
                                                                __import__("time").gmtime())
        man = pkg_mod.build(args.path, paths, args.pub, args.out, created_at=created)
        print("package  %s" % args.out)
        print("case     %s, device %s, %d receipt(s), %d records at the newest"
              % (case_id or "-", device or "-", len(paths),
                 max((e["receipt"]["message"].get("count") or 0) for e in entries)))
        print("station  %s" % man["station_fingerprint"])
        print("a verifier must already hold that fingerprint; the command it runs is")
        print("  qareen-station verify %s --expect-fingerprint %s"
              % (args.out, man["station_fingerprint"]))
        return 0

    if args.cmd == "keygen":
        os.makedirs(args.out, exist_ok=True)
        priv = os.path.join(args.out, "station.key.pem")
        pub = os.path.join(args.out, "station.pub.pem")
        if os.path.exists(priv):
            sys.stderr.write("refusing to overwrite %s\n" % priv)
            return 2
        fp = keys.generate(priv, pub, _passphrase(args))
        print("wrote %s (encrypted, 0600) and %s" % (priv, pub))
        print("key fingerprint %s" % fp)
        print("this fingerprint is the trust anchor: a verifier needs it out of band, "
              "not from the package it is checking.")
        return 0

    if args.cmd == "ledger":
        if args.lcmd == "list":
            for e in ledger_mod.load(args.ledger):
                m = (e.get("receipt") or {}).get("message") or {}
                print("%4d  %-20s %-12s %4s  %s  %s" % (e.get("seq", 0), m.get("device") or "-",
                      m.get("case") or "-", m.get("count"), str(m.get("head"))[:16], m.get("taken_at")))
            return 0
        pub = keys.load_public(args.pub)
        problems = ledger_mod.verify(args.ledger, pub)
        if problems:
            for p in problems:
                print("FAIL  %s" % p)
            print("ledger: FAIL, %d problem(s)" % len(problems))
            return 1
        n = len(ledger_mod.load(args.ledger))
        print("ledger: OK, %d receipt(s), chain intact, every signature verifies" % n)
        return 0

    ctx = _ctx(args)
    if args.cmd == "verify" and pkg_mod.sniff(args.path) == "package" and not args.expect_fingerprint:
        sys.stderr.write(
            "refusing to verify a package without the station fingerprint.\n"
            "The key inside the package cannot vouch for itself: a package that verifies on its\n"
            "own proves only that it is self-consistent. Get the fingerprint out of band (the\n"
            "station prints it at keygen, and it belongs on the provisioning record), then run\n"
            "again with --expect-fingerprint <hex>.\n")
        return 2
    if args.cmd == "checkpoint" and pkg_mod.sniff(args.path) != "directory":
        sys.stderr.write("checkpoint reads a case directory on a station; %s is not one\n"
                         % args.path)
        return 2

    root, cproblems, cdetail = _prepare(args, ctx)
    ctx.container_problems = cproblems
    ctx.container_detail = cdetail
    ctx.expect_fingerprint = getattr(args, "expect_fingerprint", "") or ""

    case = load_case(root, getattr(args, "case", ""))
    if not case.device and getattr(ctx, "bundle_device", ""):
        case.device = ctx.bundle_device
    rep = verify(case, ctx)

    if args.cmd == "verify":
        if args.json:
            print(json.dumps(render_json(rep, args.strict), indent=2))
        else:
            print(render_text(rep, args.strict, args.verbose))
        return 1 if rep.verdict(args.strict) == VERDICT_FAIL else 0

    # checkpoint
    if case.chain_state is None:
        sys.stderr.write("refusing to countersign a case with no chain state: there is nothing to "
                         "measure\n")
        return 2
    if rep.verdict(args.strict) == VERDICT_FAIL:
        sys.stderr.write("refusing to countersign a case that failed: %s\n"
                         % ", ".join(c.id for c in rep.failed))
        print(render_text(rep, args.strict))
        return 1

    key = keys.load_private(args.key, _passphrase(args))
    fp = keys.fingerprint(key.public_key())
    if ctx.pub is not None and keys.fingerprint(ctx.pub) != fp:
        sys.stderr.write("the private key does not match the public key supplied\n")
        return 2

    taken = args.taken_unix if args.taken_unix is not None else int(__import__("time").time())
    device = args.device or case.device or ""
    msg = receipt_mod.build_message(case, rep, fp, device, taken, case_digest(case),
                                    rep.verdict(args.strict), args.strict)
    rec = receipt_mod.sign(key, msg)
    entry = ledger_mod.append(args.ledger, rec)

    out = args.out or os.path.join(case.root, "receipts",
                                   "%s-%s-%s.receipt.json"
                                   % (case.case_id, msg["count"], str(msg["head"])[:16]))
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w") as f:
        json.dump(rec, f, indent=2, sort_keys=True)
        f.write("\n")

    print("countersigned %s at %s records, head %s..."
          % (case.case_id, msg["count"], str(msg["head"])[:16]))
    print("receipt  %s" % out)
    print("ledger   %s, entry %d, h %s..." % (args.ledger, entry["seq"], entry["h"][:16]))
    print("station  %s" % fp)
    if msg.get("warned"):
        print("this receipt records %d warning(s): %s"
              % (len(msg["warned"]), ", ".join(msg["warned"])))
    if msg["not_run"]:
        print("this receipt records %d check(s) that did not run: %s"
              % (len(msg["not_run"]), ", ".join(msg["not_run"])))
    return 0
