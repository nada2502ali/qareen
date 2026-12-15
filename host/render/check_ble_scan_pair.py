#!/usr/bin/env python3
"""Check the BLE opening page in both synthetic boot states."""
import json
from pathlib import Path
import sys


def check(board, verified, absent):
    issues = []
    for record, state, boot in ((verified, "provisioned-fixture", "verified"),
                                (absent, "unprovisioned", "absent")):
        actual = record.get("board"), record.get("device_state"), record.get("boot_state")
        if actual != (board, state, boot):
            issues.append(f"wanted {board}/{state}/{boot}, got {actual!r}")

    def visible(record):
        return {t["t"] for t in record["texts"] if t.get("t") and t.get("v") and not t.get("tr")}

    allowed = visible(verified)
    if "5" not in allowed or not any(t.startswith("LAST SCAN ") for t in allowed):
        issues.append("verified opening did not show the five fixture results and the last-scan label")
    if not any(t.endswith(" dBm") for t in allowed):
        issues.append("verified opening did not show an advertiser row")

    if "image not verified" not in visible(absent):
        issues.append("unprovisioned opening did not show the boot refusal")
    all_absent = {t["t"] for t in absent["texts"] if t.get("t")}
    if any(t.isdecimal() or t.endswith(" dBm") or t.startswith("ADVERTISING") for t in all_absent):
        issues.append("unprovisioned opening carries a result count or advertiser rows")
    for issue in issues:
        print(f"FAIL {board} BLE pair: {issue}")
    return int(bool(issues))


if __name__ == "__main__":
    board, verified_path, absent_path = sys.argv[1:]
    try:
        sys.exit(check(board, json.loads(Path(verified_path).read_text(encoding="utf-8")),
                       json.loads(Path(absent_path).read_text(encoding="utf-8"))))
    except (OSError, ValueError, KeyError) as error:
        sys.exit(f"FAIL {board} BLE pair: {error}")
