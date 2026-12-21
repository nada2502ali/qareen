#!/usr/bin/env python3
"""The station's own suite: a valid fixture verifies, and every way a case can be
wrong is caught by the check that names it.

Run: python3 tests/run_tests.py
Optional: QAREEN_FW_SRC=/path/to/qareen python3 tests/run_tests.py
          adds the cross-check against the firmware's own hb_chain.c.
"""
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))

from qareen_station.caseread import load_case          # noqa: E402
from qareen_station.checks import FAIL, PASS, SKIP, WARN, verify  # noqa: E402
from qareen_station.fixtures import artifact_name, build_case  # noqa: E402
from qareen_station.report import render_text          # noqa: E402

FAILED = []
PASSED = 0


def check(name, cond, extra=""):
    global PASSED
    if cond:
        PASSED += 1
        print("  ok    %s" % name)
    else:
        FAILED.append(name)
        print("  FAIL  %s%s" % (name, ("  [" + extra + "]") if extra else ""))


def status(rep, cid):
    for c in rep.checks:
        if c.id == cid:
            return c.status
    return "missing"


def run(root, case_id=""):
    return verify(load_case(root, case_id))


PAYLOADS = [(b"record 1\n", "rec1.txt"), (b"record 2\n", "rec2.txt"), (b"record 3\n", "rec3.txt")]
NAMES = [artifact_name(src, data) for data, src in PAYLOADS]


def fresh(tmp, name="case"):
    p = os.path.join(tmp, name)
    shutil.rmtree(p, ignore_errors=True)
    os.makedirs(p)
    build_case(p, payloads=PAYLOADS)
    return p


def main():
    tmp = tempfile.mkdtemp(prefix="qs-test-")
    try:
        print("a valid fixture")
        root = fresh(tmp)
        rep = run(root)
        check("verdict is PASS", rep.verdict() == "PASS", rep.verdict())
        check("11 checks ran, 10 did not", len([c for c in rep.checks if c.status != SKIP]) == 11
              and len(rep.not_run) == 10,
              "%d/%d" % (len(rep.checks) - len(rep.not_run), len(rep.not_run)))
        check("C01 says a directory has no container to check", status(rep, "C01") == SKIP)
        check("C06 passes", status(rep, "C06") == PASS)
        check("C08 passes", status(rep, "C08") == PASS)
        check("strict turns a not-run check into a failure", rep.verdict(strict=True) == "FAIL")
        check("the text report names what did not run", "checks that did not run" in render_text(rep))

        print("the bytes match the device's format strings")
        idx = open(os.path.join(root, "cases/CASE-9001/index.jsonl"), "rb").read()
        meta = open(os.path.join(root, "cases/CASE-9001/metadata", NAMES[0] + ".json"), "rb").read()
        check("index.jsonl is byte-identical to the pinned vector",
              hashlib.sha256(idx).hexdigest() == PINNED_INDEX, hashlib.sha256(idx).hexdigest())
        check("a metadata record is byte-identical to the pinned vector",
              hashlib.sha256(meta).hexdigest() == PINNED_META, hashlib.sha256(meta).hexdigest())
        check("the metadata file name carries .json twice, as the device writes it",
              os.path.exists(os.path.join(root, "cases/CASE-9001/metadata", NAMES[0] + ".json")))

        print("an edited artifact")
        root = fresh(tmp)
        p = os.path.join(root, "cases/CASE-9001/captures", NAMES[1])
        open(p, "ab").write(b"x")
        rep = run(root)
        check("C04 fails", status(rep, "C04") == FAIL)
        check("verdict is FAIL", rep.verdict() == "FAIL")

        print("an edited metadata record")
        root = fresh(tmp)
        p = os.path.join(root, "cases/CASE-9001/metadata", NAMES[1] + ".json")
        b = open(p, "rb").read().replace(b'"source":"fixture"', b'"source":"other"')
        open(p, "wb").write(b)
        rep = run(root)
        check("C06 still recomputes: the chain is over whatever bytes are there",
              status(rep, "C06") == PASS)
        check("C08 catches it: the head no longer matches the chain state", status(rep, "C08") == FAIL)

        print("a deleted metadata record")
        root = fresh(tmp)
        os.remove(os.path.join(root, "cases/CASE-9001/metadata", NAMES[1] + ".json"))
        rep = run(root)
        check("C05 fails", status(rep, "C05") == FAIL)
        check("C06 says it cannot run", status(rep, "C06") == SKIP)

        print("the last index line dropped")
        root = fresh(tmp)
        p = os.path.join(root, "cases/CASE-9001/index.jsonl")
        lines = open(p, "rb").read().splitlines(keepends=True)
        open(p, "wb").write(b"".join(lines[:2]))
        rep = run(root)
        check("C07 fails on the count", status(rep, "C07") == FAIL)
        check("C08 fails on the head", status(rep, "C08") == FAIL)

        print("two index lines reordered")
        root = fresh(tmp)
        p = os.path.join(root, "cases/CASE-9001/index.jsonl")
        lines = open(p, "rb").read().splitlines(keepends=True)
        open(p, "wb").write(b"".join([lines[1], lines[0], lines[2]]))
        rep = run(root)
        check("C03 fails: n no longer follows position", status(rep, "C03") == FAIL)

        print("a duplicate index line")
        root = fresh(tmp)
        p = os.path.join(root, "cases/CASE-9001/index.jsonl")
        lines = open(p, "rb").read().splitlines(keepends=True)
        open(p, "wb").write(b"".join(lines + [lines[0]]))
        rep = run(root)
        check("C03 fails on the repeat", status(rep, "C03") == FAIL)

        print("an artifact on the card that no record names")
        root = fresh(tmp)
        open(os.path.join(root, "cases/CASE-9001/captures/stray-0000000000000000.json"), "wb").write(b"x")
        rep = run(root)
        check("C10 fails", status(rep, "C10") == FAIL)

        print("a metadata record that no index line names")
        root = fresh(tmp)
        open(os.path.join(root, "cases/CASE-9001/metadata/orphan-0000000000000000.json.json"), "wb").write(b"{}")
        rep = run(root)
        check("C11 fails", status(rep, "C11") == FAIL)

        print("a chain state that says fewer records")
        root = fresh(tmp)
        p = os.path.join(root, "chain/CASE-9001.json")
        st = open(p).read().replace('"count":3', '"count":2')
        open(p, "w").write(st)
        rep = run(root)
        check("C07 fails", status(rep, "C07") == FAIL)

        print("a card in the pre-Q207 layout")
        root = os.path.join(tmp, "legacy")
        shutil.rmtree(root, ignore_errors=True)
        os.makedirs(root)
        build_case(root, payloads=PAYLOADS, legacy_state=True)
        rep = run(root)
        check("C09 warns instead of failing", status(rep, "C09") == WARN)
        check("the verdict is still PASS", rep.verdict() == "PASS")

        print("records with no wall clock")
        root = os.path.join(tmp, "mono")
        shutil.rmtree(root, ignore_errors=True)
        os.makedirs(root)
        build_case(root, payloads=PAYLOADS, time_source="monotonic-only")
        rep = run(root)
        check("C12 passes", status(rep, "C12") == PASS)

        print("a record that claims a disciplined clock and carries none")
        root = os.path.join(tmp, "liar")
        shutil.rmtree(root, ignore_errors=True)
        os.makedirs(root)
        build_case(root, payloads=PAYLOADS)
        p = os.path.join(root, "cases/CASE-9001/metadata", NAMES[0] + ".json")
        b = open(p, "rb").read().replace(b'"time_unix":1767225660', b'"time_unix":-1')
        open(p, "wb").write(b)
        rep = run(root)
        check("C12 fails", status(rep, "C12") == FAIL)

        print("an empty case")
        root = os.path.join(tmp, "empty")
        shutil.rmtree(root, ignore_errors=True)
        os.makedirs(root)
        build_case(root, payloads=[])
        rep = run(root)
        check("C03 warns that there is nothing to verify", status(rep, "C03") == WARN)
        check("C04 says it cannot run", status(rep, "C04") == SKIP)
        check("no check failed", rep.verdict() == "PASS")

        print("a checkpoint in the pre-QRCK1 format")
        root = fresh(tmp)
        open(os.path.join(root, "cases/CASE-9001/chain.sig"), "wb").write(
            b"\x02\x00\x00\x00" + b"\x00" * 384)
        rep = run(root)
        check("C14 refuses it by name instead of reading it as QRCK1", status(rep, "C14") == FAIL)
        check("and says what it looks like",
              any("older shape" in c.detail for c in rep.checks))
        check("C15 says it has no key to check with", status(rep, "C15") == SKIP)

        print("a checkpoint that says QRCK1 and holds nothing")
        root = fresh(tmp)
        open(os.path.join(root, "cases/CASE-9001/chain.sig"), "wb").write(
            b"QRCK1" + b"\x00" * 120)
        rep = run(root)
        check("C14 fails it: the magic alone is not a checkpoint", status(rep, "C14") == FAIL)

        print("a case.json that is not an object")
        root = fresh(tmp)
        p = os.path.join(root, "cases/CASE-9001/case.json")
        open(p, "w").write("[]")
        rep = run(root)
        check("a list case.json fails the check that reads it", status(rep, "C02") == FAIL,
              status(rep, "C02"))
        check("and the verdict is FAIL, not PASS with a stray line", rep.verdict() == "FAIL")
        root = fresh(tmp)
        open(os.path.join(root, "cases/CASE-9001/case.json"), "w").write("[1]")
        code, out = cli("verify", root)
        check("a truthy non-object case.json does not crash the tool", "Traceback" not in out, out[-200:])
        check("and it exits 1", code == 1, str(code))

        print("a path that is not a case")
        rep = run(os.path.join(tmp, "nope"))
        check("the report fails and says why", rep.verdict() == "FAIL"
              and any("no directory" in c.detail for c in rep.checks))

        print("the exit status a script sees")
        root = fresh(tmp)
        code = subprocess.run([sys.executable, "-m", "qareen_station", "verify", root],
                              cwd=os.path.dirname(HERE), capture_output=True).returncode
        check("a clean case exits 0", code == 0, str(code))
        code = subprocess.run([sys.executable, "-m", "qareen_station", "verify", root, "--strict"],
                              cwd=os.path.dirname(HERE), capture_output=True).returncode
        check("--strict exits 1 when a check could not run", code == 1, str(code))
        open(os.path.join(root, "cases/CASE-9001/captures/stray-0000000000000000.json"), "wb").write(b"x")
        code = subprocess.run([sys.executable, "-m", "qareen_station", "verify", root],
                              cwd=os.path.dirname(HERE), capture_output=True).returncode
        check("a failed check exits 1", code == 1, str(code))

        print("receipts and the ledger")
        receipts_and_ledger(tmp)

        print("device identity and revocation")
        identity_and_revocation(tmp)

        print("bundles and packages")
        bundles_and_packages(tmp)

        print("the checkpoint format against the firmware's own hb_ckpt.c")
        ckpt_xcheck(tmp)

        print("the chain against the firmware's own hb_chain.c")
        xcheck(tmp)

    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    print("\n%d passed, %d failed" % (PASSED, len(FAILED)))
    for f in FAILED:
        print("  failed: %s" % f)
    return 1 if FAILED else 0


PINNED_INDEX = "e31cb0693f9a8340c32e29a87fbae2fac066dbf2ee5ed21ae090d015535fa27e"
PINNED_META = "38d51e5d90943d5409e558a384885a0cb84400dac8625773b380adb7fce57d7d"


def line_status(out, cid):
    """The verdict on one check, from the text report the command actually printed."""
    for line in out.splitlines():
        t = line.split()
        if t and t[0] == cid:
            for word in ("PASS", "FAIL", "SKIP", "WARN"):
                if word in t:
                    return word
    return "missing"


def cli(*args, env=None):
    e = dict(os.environ)
    e["QAREEN_STATION_PASSPHRASE"] = "suite-passphrase"
    if env:
        e.update(env)
    r = subprocess.run([sys.executable, "-m", "qareen_station"] + list(args),
                       cwd=os.path.dirname(HERE), capture_output=True, text=True, env=e)
    return r.returncode, r.stdout + r.stderr


def receipts_and_ledger(tmp):
    """S2: a receipt, the ledger it lives in, and the case that comes back shorter."""
    try:
        import cryptography  # noqa: F401
    except ImportError:
        print("  skip  cryptography is not installed")
        return
    keys_dir = os.path.join(tmp, "keys")
    ledger = os.path.join(tmp, "ledger.jsonl")
    code, out = cli("keygen", "--out", keys_dir)
    check("keygen writes a key", code == 0 and os.path.exists(os.path.join(keys_dir, "station.key.pem")), out.strip())
    check("the private key is not world readable",
          (os.stat(os.path.join(keys_dir, "station.key.pem")).st_mode & 0o077) == 0)

    root = os.path.join(tmp, "signed")
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(root)
    build_case(root, payloads=PAYLOADS, device="QR-0A1B2C")
    code, out = cli("checkpoint", root, "--key", os.path.join(keys_dir, "station.key.pem"),
                    "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"),
                    "--taken-unix", "1767226000")
    check("a clean case is countersigned", code == 0, out.strip())
    check("the ledger has one entry", len(open(ledger).read().strip().splitlines()) == 1)

    code, out = cli("verify", root, "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"))
    check("the case verifies against its own receipt", code == 0, out.strip()[-200:])
    check("C17 passes", line_status(out, "C17") == "PASS", line_status(out, "C17"))
    check("C18 passes", line_status(out, "C18") == "PASS", line_status(out, "C18"))

    code, out = cli("ledger", "verify", "--ledger", ledger,
                    "--pub", os.path.join(keys_dir, "station.pub.pem"))
    check("the ledger verifies", code == 0, out.strip())

    print("  the receipt carries the warnings, not only the passes")
    legacy = os.path.join(tmp, "warned")
    shutil.rmtree(legacy, ignore_errors=True)
    os.makedirs(legacy)
    build_case(legacy, payloads=PAYLOADS, legacy_state=True, device="QR-0A1B2C")
    wledger = os.path.join(tmp, "warned-ledger.jsonl")
    wrec = os.path.join(tmp, "warned.receipt.json")
    code, out = cli("checkpoint", legacy, "--key", os.path.join(keys_dir, "station.key.pem"),
                    "--ledger", wledger, "--pub", os.path.join(keys_dir, "station.pub.pem"),
                    "--out", wrec, "--taken-unix", "1767227000")
    check("a case with a warning is still countersigned", code == 0, out.strip())
    check("the receipt records the warning it signed over", "C09" in out, out.strip()[-200:])
    body = json.load(open(wrec))["message"]
    check("and names it beside ran and not_run", body.get("warned") == ["C09"], str(body.get("warned")))

    print("  the case comes back shorter")
    rolled = os.path.join(tmp, "rolled")
    shutil.rmtree(rolled, ignore_errors=True)
    os.makedirs(rolled)
    build_case(rolled, payloads=PAYLOADS[:2], device="QR-0A1B2C")
    code, out = cli("verify", rolled, "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"))
    check("a two-record case exits 1", code == 1, out.strip()[-200:])
    check("C18 names the rollback", any(l.strip().startswith("C18") and "FAIL" in l for l in out.splitlines()))

    print("  a case that never came back at all")
    other = os.path.join(tmp, "other")
    shutil.rmtree(other, ignore_errors=True)
    os.makedirs(other)
    build_case(other, payloads=PAYLOADS, case_id="CASE-9002", device="QR-0A1B2C")
    code, out = cli("verify", other, "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"))
    check("an unsigned case is not failed, it says it was never countersigned",
          code == 0 and "never been countersigned" in out, out.strip()[-200:])

    print("  the wrong station key")
    other_keys = os.path.join(tmp, "keys2")
    cli("keygen", "--out", other_keys)
    code, out = cli("verify", root, "--ledger", ledger, "--pub", os.path.join(other_keys, "station.pub.pem"))
    check("a receipt checked against another key fails", code == 1, out.strip()[-200:])
    check("and says why", "does not verify" in out or "other than the one supplied" in out)

    print("  a tampered ledger")
    lines = open(ledger).read().strip().splitlines()
    import base64
    entry = json.loads(lines[0])
    msg = entry["receipt"]["message"]
    msg["count"] = 99
    entry["receipt"]["message_b64"] = base64.b64encode(
        __import__("qareen_station.canon", fromlist=["canon"]).canon(msg)).decode()
    open(ledger + ".tampered", "w").write(json.dumps(entry) + "\n")
    code, out = cli("ledger", "verify", "--ledger", ledger + ".tampered",
                    "--pub", os.path.join(keys_dir, "station.pub.pem"))
    check("a rewritten ledger entry fails", code == 1, out.strip())

    print("  refusing to countersign a failing case")
    bad = os.path.join(tmp, "bad")
    shutil.rmtree(bad, ignore_errors=True)
    os.makedirs(bad)
    build_case(bad, payloads=PAYLOADS, device="QR-0A1B2C")
    open(os.path.join(bad, "cases/CASE-9001/captures/stray-0000000000000000.json"), "wb").write(b"x")
    before = len(open(ledger).read().strip().splitlines())
    code, out = cli("checkpoint", bad, "--key", os.path.join(keys_dir, "station.key.pem"),
                    "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"))
    after = len(open(ledger).read().strip().splitlines())
    check("it refuses", code == 1, out.strip()[-200:])
    check("and the ledger did not grow", before == after)

    print("  a second receipt")
    code, out = cli("checkpoint", root, "--key", os.path.join(keys_dir, "station.key.pem"),
                    "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"),
                    "--taken-unix", "1767226100")
    entries = [json.loads(l) for l in open(ledger).read().strip().splitlines()]
    check("the second entry links to the first",
          len(entries) == 2 and entries[1]["prev"] == entries[0]["h"] and entries[1]["seq"] == 2)
    code, out = cli("verify", root, "--ledger", ledger, "--pub", os.path.join(keys_dir, "station.pub.pem"))
    check("the case still verifies with two receipts for it", code == 0, out.strip()[-200:])


def xcheck(tmp):
    fw = os.environ.get("QAREEN_FW_SRC", "/tmp/q/qareen")
    chain_c = os.path.join(fw, "components/qareen/src/core/hb_chain.c")
    if not os.path.exists(chain_c):
        print("  skip  no firmware checkout at %s (set QAREEN_FW_SRC)" % fw)
        return
    lib = "/usr/lib/x86_64-linux-gnu/libcrypto.so.3"
    exe = os.path.join(tmp, "xcheck")
    cmd = ["gcc", "-I", os.path.dirname(chain_c), os.path.join(HERE, "chain_xcheck.c"),
           chain_c, lib, "-o", exe]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print("  skip  could not compile hb_chain.c: %s" % (r.stderr.strip().splitlines() or [""])[-1])
        return
    records = [b'{"file":"a-0123456789abcdef.json","bytes":9,"sha256":"x"}\n',
               b'{"file":"b-0123456789abcdef.json","bytes":9,"sha256":"y"}\n',
               b'{"file":"c-0123456789abcdef.json","bytes":9,"sha256":"z"}\n']
    path = os.path.join(tmp, "records.bin")
    with open(path, "wb") as f:
        for rec in records:
            f.write(len(rec).to_bytes(4, "little"))
            f.write(rec)
    out = subprocess.run([exe, path], capture_output=True, text=True)
    from qareen_station import chain as chainmod
    mine = chainmod.head_from_records(records).hex()
    check("hb_chain.c and the station agree on the head", out.stdout.strip() == mine,
          "%s vs %s" % (out.stdout.strip()[:16], mine[:16]))
def identity_and_revocation(tmp):
    """S4: the label bound to a key by a certificate, the head signed by the device,
    and a revocation that ends standing without disowning the past."""
    try:
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import padding
    except ImportError:
        print("  skip  cryptography is not installed")
        return

    keys_dir = os.path.join(tmp, "s4keys")
    dev = os.path.join(tmp, "s4dev")
    ledger = os.path.join(tmp, "s4ledger.jsonl")
    code, out = cli("keygen", "--out", keys_dir)
    check("a station key", code == 0, out.strip())
    code, out = cli("device-keygen", "--out", dev)
    check("a device key, RSA-3072", code == 0 and "RSA-3072" in out, out.strip())
    check("and it says it is a fixture", "fixture standing in" in out)
    pub = os.path.join(keys_dir, "station.pub.pem")
    skey = os.path.join(keys_dir, "station.key.pem")

    root = os.path.join(tmp, "s4case")
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(root)
    code, out = cli("fixture", root, "--device", "QR-0A1B2C", "--device-key", dev)
    check("a case with a device-signed head", code == 0, out.strip())
    check("the fixture says the head is signed by a fixture key",
          "fixture checkpoint key" in out, out.strip())

    ckpt_pub = os.path.join(dev, "device.pub.pem")
    code, out = cli("verify", root, "--pub", pub)
    check("without a certificate the label is not evidence", line_status(out, "C13") == "SKIP")
    check("the checkpoint parses", line_status(out, "C14") == "PASS", line_status(out, "C14"))
    check("and without the checkpoint key its signature cannot be checked",
          line_status(out, "C15") == "SKIP")

    print("  the provisioning ceremony")
    ch = os.path.join(tmp, "challenge.bin")
    code, out = cli("provision", "--new-challenge", ch)
    check("the station makes a 32-byte challenge", code == 0 and os.path.getsize(ch) == 32)
    challenge = open(ch, "rb").read()
    dk = serialization.load_pem_private_key(
        open(os.path.join(dev, "device.key.pem"), "rb").read(),
        password=b"suite-passphrase")
    sigp = os.path.join(tmp, "challenge.sig")
    open(sigp, "wb").write(dk.sign(challenge, padding.PSS(mgf=padding.MGF1(hashes.SHA256()),
                                                          salt_length=hashes.SHA256().digest_size),
                                   hashes.SHA256()))
    rec = os.path.join(tmp, "provision.json")
    code, out = cli("provision", "--serial", "QR-0A1B2C",
                    "--device-pub", os.path.join(dev, "device.pub.pem"),
                    "--key-id", "2", "--challenge-file", ch, "--challenge-sig-file", sigp,
                    "--readback-sha256", "ab" * 32, "--key", skey, "--ledger", ledger,
                    "--out", rec, "--issued-unix", "1767225000")
    check("a proven ceremony is written down", code == 0, out.strip())
    check("and the record notes the readback", "provisioned QR-0A1B2C" in out)

    bad = os.path.join(tmp, "badchallenge.sig")
    open(bad, "wb").write(b"\x00" * 384)
    code, out = cli("provision", "--serial", "QR-0A1B2C",
                    "--device-pub", os.path.join(dev, "device.pub.pem"),
                    "--key-id", "2", "--challenge-file", ch, "--challenge-sig-file", bad,
                    "--readback-sha256", "ab" * 32,
                    "--key", skey, "--out", os.path.join(tmp, "never.json"),
                    "--issued-unix", "1767225000")
    check("a claim without a signature is refused", code == 1, str(code))
    check("and the refusal says claim, not provisioning",
          "claim, not a provisioning" in out, out.strip()[-200:])
    check("nothing was written", not os.path.exists(os.path.join(tmp, "never.json")))

    cert = os.path.join(tmp, "cert.json")
    code, out = cli("device-cert", "--record", rec, "--key", skey, "--out", cert,
                    "--issued-unix", "1767225100")
    check("the certificate is issued", code == 0, out.strip())

    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert, "--ckpt-pub", ckpt_pub)
    check("C13 passes: the label is bound to a key", line_status(out, "C13") == "PASS",
          line_status(out, "C13"))
    check("C15 passes: the head is signed by the checkpoint key", line_status(out, "C15") == "PASS",
          line_status(out, "C15"))

    print("  a certificate and a case that disagree")
    other = os.path.join(tmp, "s4other")
    shutil.rmtree(other, ignore_errors=True)
    os.makedirs(other)
    cli("fixture", other, "--device", "QR-999999", "--device-key", dev)
    code, out = cli("verify", other, "--pub", pub, "--device-cert", cert)
    check("C13 fails", line_status(out, "C13") == "FAIL")
    check("and prints both labels", "QR-999999" in out and "QR-0A1B2C" in out)
    check("the case exits 1", code == 1)

    print("  a head signed by someone else")
    root2 = os.path.join(tmp, "s4tamper")
    shutil.rmtree(root2, ignore_errors=True)
    os.makedirs(root2)
    cli("fixture", root2, "--device", "QR-0A1B2C", "--device-key", dev)
    sp = os.path.join(root2, "cases/CASE-9001/chain.sig")
    blob = bytearray(open(sp, "rb").read())
    blob[30] ^= 0xFF
    open(sp, "wb").write(bytes(blob))
    code, out = cli("verify", root2, "--pub", pub, "--device-cert", cert, "--ckpt-pub", ckpt_pub)
    check("C15 fails on a signature that does not verify", line_status(out, "C15") == "FAIL")

    print("  revocation")
    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert)
    check("C19 without a list is not run", line_status(out, "C19") == "SKIP")
    check("and says offline verification cannot learn of one",
          "cannot learn of a revocation" in out, "")

    lst_late = os.path.join(tmp, "revocations-late.json")
    code, out = cli("revoke", "--serial", "QR-0A1B2C", "--at-unix", "1767239000",
                    "--reason", "lost", "--key", skey, "--ledger", ledger)
    check("a revocation is recorded", code == 0, out.strip())
    check("and says nothing is pushed", "nothing is pushed" in out)
    code, out = cli("revocations", "export", "--ledger", ledger, "--key", skey,
                    "--out", lst_late, "--made-unix", "1767240000")
    check("the list is exported", code == 0, out.strip())
    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert,
                    "--revocations", lst_late)
    check("records before the revocation stay valid", line_status(out, "C19") == "PASS",
          line_status(out, "C19"))
    check("and the report says so", "predates it" in out, "")

    print("  the key block the station recorded")
    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert, "--ckpt-pub", ckpt_pub)
    check("C21 passes on the certificate's readback", line_status(out, "C21") == "PASS",
          line_status(out, "C21"))
    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert,
                    "--provision", rec, "--ckpt-pub", ckpt_pub)
    check("C21 still passes when the record is supplied too", line_status(out, "C21") == "PASS")
    other = os.path.join(tmp, "other-provision.json")
    ch2 = os.path.join(tmp, "challenge2.bin")
    cli("provision", "--new-challenge", ch2)
    chb = open(ch2, "rb").read()
    sig2 = os.path.join(tmp, "challenge2.sig")
    open(sig2, "wb").write(dk.sign(chb, padding.PSS(mgf=padding.MGF1(hashes.SHA256()),
                                                    salt_length=hashes.SHA256().digest_size),
                                   hashes.SHA256()))
    code, out = cli("provision", "--serial", "QR-0A1B2C",
                    "--device-pub", os.path.join(dev, "device.pub.pem"), "--key-id", "2",
                    "--challenge-file", ch2, "--challenge-sig-file", sig2,
                    "--readback-sha256", "cd" * 32, "--key", skey, "--out", other,
                    "--issued-unix", "1767225000")
    check("a second record with a different readback is written", code == 0, out.strip())
    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert,
                    "--provision", other, "--ckpt-pub", ckpt_pub)
    check("C21 fails when the record and the certificate disagree about the key block",
          line_status(out, "C21") == "FAIL", line_status(out, "C21"))
    code, out = cli("provision", "--serial", "QR-0A1B2C",
                    "--device-pub", os.path.join(dev, "device.pub.pem"), "--key-id", "2",
                    "--challenge-file", ch, "--challenge-sig-file", sigp,
                    "--key", skey, "--out", os.path.join(tmp, "norb.json"),
                    "--issued-unix", "1767225000")
    check("a provisioning record with no readback is refused", code == 1, str(code))
    check("and the refusal says what such a record binds",
          "binds nothing" in out, out.strip()[-200:])

    print("  the ledger's own verifier, with a revocation in it")
    code, out = cli("ledger", "verify", "--ledger", ledger, "--pub", pub)
    check("the ledger verifies with a signed revocation entry in it", code == 0,
          out.strip()[-200:])

    print("  a revocation the station did not sign")
    from qareen_station import ledger as _ledger
    forged = os.path.join(tmp, "forged-ledger.jsonl")
    shutil.copy(ledger, forged)
    _ledger.append(forged, {"v": 1, "kind": "qareen-revocation", "station": "hand-written",
                            "serial": "DEV-1", "at_unix": 1,
                            "at": "1970-01-01T00:00:01Z", "reason": "by hand"})
    code, out = cli("ledger", "verify", "--ledger", forged, "--pub", pub)
    check("the ledger verifier catches an entry it did not sign", code == 1, str(code))
    forged_out = os.path.join(tmp, "forged-list.json")
    code, out = cli("revocations", "export", "--ledger", forged, "--key", skey,
                    "--out", forged_out)
    check("an export out of a ledger holding an unsigned revocation is refused", code == 1,
          str(code))
    check("the refusal says the station would be vouching for what it never issued",
          "never issued" in out, out.strip()[-220:])
    check("and no list was written", not os.path.exists(forged_out))

    lst_early = os.path.join(tmp, "revocations-early.json")
    ledger2 = os.path.join(tmp, "s4ledger2.jsonl")
    code, out = cli("revoke", "--serial", "QR-0A1B2C", "--at-unix", "1767224000",
                    "--reason", "stolen before this", "--key", skey, "--ledger", ledger2)
    cli("revocations", "export", "--ledger", ledger2, "--key", skey,
        "--out", lst_early, "--made-unix", "1767240000")
    code, out = cli("verify", root, "--pub", pub, "--device-cert", cert,
                    "--revocations", lst_early)
    check("records after the revocation fail by name", line_status(out, "C19") == "FAIL",
          line_status(out, "C19"))
    check("and the report names the revocation time", "was revoked at" in out, "")

    print("  a list signed by another key")
    code, out = cli("verify", root, "--pub", os.path.join(dev, "device.pub.pem"),
                    "--device-cert", cert, "--revocations", lst_late)
    check("a list that does not verify under the station key fails",
          line_status(out, "C19") == "FAIL")


def ckpt_xcheck(tmp):
    """Both ends, in both directions: the firmware's parser reads what the station
    writes, and the station reads what this tree's layout produces."""
    fw = os.environ.get("QAREEN_FW_SRC", "")
    if not fw:
        print("  skip  ckpt_xcheck.c: QAREEN_FW_SRC is not set, so there is no other end to compare")
        return
    core = os.path.join(fw, "components/qareen/src/core")
    if not os.path.exists(os.path.join(core, "hb_ckpt.c")):
        print("  skip  ckpt_xcheck.c: %s has no hb_ckpt.c" % core)
        return
    exe = os.path.join(tmp, "ckpt_xcheck")
    r = subprocess.run(["cc", "-I" + core, os.path.join(HERE, "ckpt_xcheck.c"),
                        os.path.join(core, "hb_ckpt.c"), "-o", exe],
                       capture_output=True, text=True)
    check("the firmware's own hb_ckpt.c compiles against the harness", r.returncode == 0,
          r.stderr.strip()[:300])
    if r.returncode != 0:
        return

    from cryptography.hazmat.primitives import serialization
    from cryptography.hazmat.primitives.asymmetric import rsa
    from qareen_station import keys as _keys, qrck1
    key = rsa.generate_private_key(public_exponent=65537, key_size=3072)
    head = bytes(range(32))

    print("  the station writes, the firmware reads")
    blob = qrck1.build(head, key, 2)
    check("a QRCK v1 checkpoint is %d bytes" % qrck1.OFF_SIG + "+384", len(blob) == 428, str(len(blob)))
    path = os.path.join(tmp, "station.ckpt")
    open(path, "wb").write(blob)
    r = subprocess.run([exe, "parse", path], capture_output=True, text=True)
    check("the firmware's parser accepts it", r.returncode == 0, r.stdout.strip() or r.stderr.strip())
    check("with the key id the station signed under", "key_id=2" in r.stdout, r.stdout.strip())
    check("and the head the station put in it", head.hex() in r.stdout, r.stdout.strip())

    print("  the layout this module used to write, through the firmware's parser")
    old = (b"QRCK1" + struct.pack("<III", 2, 1, 384) + b"\x00" * 384 + head)
    oldpath = os.path.join(tmp, "old-layout.ckpt")
    open(oldpath, "wb").write(old)
    r = subprocess.run([exe, "parse", oldpath], capture_output=True, text=True)
    check("the firmware refuses the station's old layout by name",
          "verdict=bad_version" in r.stdout, r.stdout.strip())
    check("and says the version it read, which was the ASCII 1 of a five-byte magic",
          "version 49" in r.stdout, r.stdout.strip())

    print("  the firmware's layout, the station reads")
    fwpath = os.path.join(tmp, "firmware.ckpt")
    r = subprocess.run([exe, "write", fwpath, head.hex(), "2"], capture_output=True, text=True)
    check("the harness lays a blob out to hb_ckpt.h", r.returncode == 0, r.stderr.strip())
    cp, problems = qrck1.parse(open(fwpath, "rb").read())
    check("the station parses the firmware's layout", not problems, str(problems))
    check("with the same key id and head",
          cp and cp["key_id"] == 2 and cp["head"] == head, str(cp and (cp["key_id"], cp["head"].hex())))
    check("and its zero signature does not verify",
          qrck1.verify(cp, key.public_key()) != "", "")


def rebuild(path, entries, over=None, version=2, hdr_count=None):
    """Write a bundle by hand, so the reader is tested against input it did not build."""
    import hashlib as _h
    from qareen_station.bundle import MAGIC
    m = {
        "v": version, "kind": "qareen-case-bundle", "case": "CASE-9001",
        "device": "QR-0A1B2C", "count": 3, "head": "0" * 64,
        "created_unix": 1767225600, "time_source": "sntp",
        "files": [{"name": n, "kind": k, "bytes": len(d), "sha256": _h.sha256(d).hexdigest()}
                  for k, n, d in entries],
    }
    if over:
        m.update(over)
    body = json.dumps(m, separators=(",", ":"), ensure_ascii=True).encode("ascii")
    payload = b"".join(d for _, _, d in entries)
    head = (MAGIC + struct.pack("<BBHIIQ", version, 0, 0, len(body),
                                len(entries) if hdr_count is None else hdr_count, len(payload))
            + body + payload)
    with open(path, "wb") as f:
        f.write(head + _h.sha256(head).digest())


def entries_of(bundle_path):
    from qareen_station import bundle as bmod
    m, files, probs = bmod.parse(bundle_path)
    if probs:
        raise SystemExit("the good bundle does not parse: %s" % probs)
    return list(files)


def refused(out, needle):
    """A refusal that names the byte and the field."""
    return needle in out


def bundles_and_packages(tmp):
    """S3: a bundle the device will write, the reader that refuses what does not match,
    and the package a stranger verifies."""
    from qareen_station import bundle as bmod

    root = os.path.join(tmp, "bundlecase")
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(root)
    case = load_case(root) if False else None
    build_case(root, payloads=PAYLOADS, device="QR-0A1B2C")
    good = os.path.join(tmp, "case.qcase")
    bmod.write_bundle(good, load_case(root), device="QR-0A1B2C")
    check("a bundle is written from a case", os.path.exists(good))

    print("  a bundle the reader accepts")
    code, out = cli("verify", good)
    check("a valid bundle exits 0", code == 0, out.strip()[-300:])
    check("C01 passes on a bundle", line_status(out, "C01") == "PASS", line_status(out, "C01"))
    check("C03 passes on the extracted records", line_status(out, "C03") == "PASS")
    check("C13 still says the label is not evidence", line_status(out, "C13") == "SKIP")

    print("  version 1")
    v1 = os.path.join(tmp, "v1.qcase")
    blob = bytearray(open(good, "rb").read())
    blob[4] = 1
    open(v1, "wb").write(bytes(blob))
    code, out = cli("verify", v1)
    check("a v1 bundle is refused", code == 1, str(code))
    check("the refusal says it was a pre-release format that never shipped",
          "pre-release format that never shipped" in out, out.strip()[-300:])
    check("the refusal names the byte and the field", "byte 4 (version)" in out)

    print("  a tampered payload")
    bad = os.path.join(tmp, "tampered.qcase")
    blob = bytearray(open(good, "rb").read())
    blob[-40] ^= 0xFF
    open(bad, "wb").write(bytes(blob))
    code, out = cli("verify", bad)
    check("a tampered bundle is refused", code == 1)
    check("the refusal names the trailing digest and its byte range",
          "trailing digest" in out and "bytes " in out, out.strip()[-300:])

    print("  a bad magic")
    bad = os.path.join(tmp, "magic.qcase")
    blob = bytearray(open(good, "rb").read())
    blob[0:4] = b"QEXQ"
    open(bad, "wb").write(bytes(blob))
    code, out = cli("verify", bad)
    check("a bad magic is refused at bytes 0-3", code == 1 and "bytes 0-3" in out)

    ents = entries_of(good)
    idx_names = [n for k, n, _ in ents if k == "index"]
    meta_names = [n for k, n, _ in ents if k == "metadata"]
    import json as _json
    index_names = []
    for k, n, d in ents:
        if k == "index":
            index_names = [_json.loads(l)["file"] for l in d.decode().splitlines() if l.strip()]
    check("the fixture bundle indexes three records", len(index_names) == 3, str(index_names))

    print("  no chain state")
    p = os.path.join(tmp, "nostate.qcase")
    rebuild(p, [e for e in ents if e[0] != "chain_state"])
    code, out = cli("verify", p)
    check("a bundle with no chain state is refused", code == 1)
    check("the refusal names the missing file", "chain_state" in out, out.strip()[-300:])

    print("  a metadata record missing for an indexed capture")
    drop = meta_names[1]
    p = os.path.join(tmp, "nometa.qcase")
    rebuild(p, [e for e in ents if e[1] != drop])
    code, out = cli("verify", p)
    check("a bundle missing a metadata record is refused", code == 1)
    check("the refusal names the record", drop in out, out.strip()[-300:])

    print("  a capture the index does not name")
    p = os.path.join(tmp, "extra.qcase")
    rebuild(p, ents + [("capture", "stray-0000000000000000.json", b"x")])
    code, out = cli("verify", p)
    check("a bundle with an unindexed capture is refused", code == 1)
    check("the refusal names the stray file", "stray-0000000000000000.json" in out)

    print("  a metadata record the index does not name")
    p = os.path.join(tmp, "orphan.qcase")
    rebuild(p, ents + [("metadata", "orphan-0000000000000000.json.json", b"{}")])
    code, out = cli("verify", p)
    check("a bundle with an orphan metadata record is refused", code == 1)
    check("the refusal names the orphan", "orphan-0000000000000000" in out)

    print("  a duplicate name")
    p = os.path.join(tmp, "dup.qcase")
    rebuild(p, ents + [ents[0]])
    code, out = cli("verify", p)
    check("a duplicate entry name is refused", code == 1 and "repeats the name" in out)

    print("  a header that disagrees with its manifest")
    p = os.path.join(tmp, "count.qcase")
    rebuild(p, ents, hdr_count=5)
    code, out = cli("verify", p)
    check("a count that disagrees is refused", code == 1)
    check("the refusal names file_count", "file_count" in out, out.strip()[-300:])

    print("  a chain state named for another case")
    p = os.path.join(tmp, "wrongcase.qcase")
    rebuild(p, [("case", n, d) if k == "chain_state" else (k, n, d) for k, n, d in ents])
    code, out = cli("verify", p)
    check("a chain state whose name is not <case>.json is refused", code == 1)

    try:
        import cryptography  # noqa: F401
    except ImportError:
        print("  skip  packages need cryptography for the station key")
        return

    import zipfile

    print("  a package, and the fingerprint it cannot do without")
    keys_dir = os.path.join(tmp, "pkgkeys")
    ledger = os.path.join(tmp, "pkgledger.jsonl")
    code, out = cli("keygen", "--out", keys_dir)
    pub = os.path.join(keys_dir, "station.pub.pem")
    fp = ""
    for line in out.splitlines():
        if line.startswith("key fingerprint "):
            fp = line.split()[-1]
    check("keygen prints a fingerprint", len(fp) == 64, fp)
    code, out = cli("checkpoint", root, "--key", os.path.join(keys_dir, "station.key.pem"),
                    "--ledger", ledger, "--pub", pub, "--taken-unix", "1767226000")
    check("the bundle's case is countersigned", code == 0, out.strip())

    pkg = os.path.join(tmp, "case.qpkg")
    code, out = cli("package", good, "--ledger", ledger, "--pub", pub, "--out", pkg)
    check("a package is assembled", code == 0, out.strip())
    check("the package prints the fingerprint a verifier needs", fp in out)

    code, out = cli("verify", pkg)
    check("verifying a package without the fingerprint is refused", code == 2, str(code))
    check("the refusal says the key cannot vouch for itself",
          "cannot vouch for itself" in out, out.strip()[-300:])

    code, out = cli("verify", pkg, "--expect-fingerprint", fp)
    check("a package verifies with the fingerprint the recipient holds", code == 0,
          out.strip()[-400:])
    check("C01 passes on the package", line_status(out, "C01") == "PASS")
    check("C17 passes: the receipt inside matches the case", line_status(out, "C17") == "PASS")
    check("C18 passes", line_status(out, "C18") == "PASS")
    check("C20 passes", line_status(out, "C20") == "PASS")
    check("C13 still refuses to call the label evidence", line_status(out, "C13") == "SKIP")

    code, out = cli("verify", pkg, "--expect-fingerprint", "0" * 64)
    check("a package signed by another key fails against the held fingerprint", code == 1)
    check("C20 says which key signed it", line_status(out, "C20") == "FAIL")

    print("  a package whose member names a path outside the extraction root")
    evil = os.path.join(tmp, "escape.qpkg")
    escaped = os.path.join(tempfile.gettempdir(), "ESCAPED-BY-PACKAGE.txt")
    if os.path.exists(escaped):
        os.remove(escaped)
    payload = b"this file must never be written\n"
    with zipfile.ZipFile(pkg) as zin:
        man = json.loads(zin.read("manifest.json"))
        bodies = {i.filename: zin.read(i.filename) for i in zin.infolist()}
    man["files"].append({"name": "../ESCAPED-BY-PACKAGE.txt",
                         "sha256": hashlib.sha256(payload).hexdigest(),
                         "bytes": len(payload)})
    from qareen_station.canon import canon
    with zipfile.ZipFile(evil, "w") as zout:
        zout.writestr("manifest.json", canon(man))
        for name, data in bodies.items():
            if name != "manifest.json":
                zout.writestr(name, data)
        zout.writestr("../ESCAPED-BY-PACKAGE.txt", payload)
    code, out = cli("verify", evil, "--expect-fingerprint", fp)
    check("a package with a traversing member name is refused", code == 1, str(code))
    check("C01 names it rather than passing", line_status(out, "C01") == "FAIL")
    check("the refusal says nothing from a package is used as a path",
          "nothing from a package is ever used as a path" in out, out.strip()[-300:])
    check("and nothing was written outside the extraction root", not os.path.exists(escaped))

    print("  a package with a member swapped")
    bad_pkg = os.path.join(tmp, "swapped.qpkg")
    with zipfile.ZipFile(pkg) as zin, zipfile.ZipFile(bad_pkg, "w") as zout:
        for item in zin.infolist():
            data = zin.read(item.filename)
            if item.filename == "case.qcase":
                data = data[:-1] + bytes([data[-1] ^ 0xFF])
            zout.writestr(item, data)
    code, out = cli("verify", bad_pkg, "--expect-fingerprint", fp)
    check("a package whose bundle no longer matches its manifest is refused", code == 1)
    check("C01 names the member that does not hash", line_status(out, "C01") == "FAIL")


if __name__ == "__main__":
    sys.exit(main())
