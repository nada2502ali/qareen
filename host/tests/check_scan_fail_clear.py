#!/usr/bin/env python3
"""A22: a scan whose records could not be read does not leave the previous scan on the page.

The defect: when esp_wifi_scan_get_ap_records failed, hb_hal_wifi_scan freed its buffer and returned an error
without touching the cache. hb_hal_wifi_results() kept answering from the scan before it, so a caller that
ignored the code - app_wifi's window callback does - drew a list of access points the radio had just failed to
read, and the page said the radio saw them.

The instrument, and its limit, said plainly: hb_hal_wifi.c is the device path and is compiled nowhere on the
host, and host/port/include/esp_wifi.h deliberately carries one symbol because a stub header that grows is a
header that will disagree with the device one day. So this is a source check on the failure branch, not a
behavioural one. It holds the branch to the three things the fix decided: the cache is cleared, the count the
caller passed is cleared, and the branch returns an error rather than HB_OK. What it cannot see is a second
failure path added inside the same function that returns an error without clearing - that is a reading of the
diff, and it is named here so nobody treats a green as coverage it does not have.
"""
import pathlib
import re
import sys

SRC = pathlib.Path(__file__).resolve().parents[2] / "components/qareen/interfaces/hb_hal_wifi.c"


def branch_body(text, header_re):
    """The text between the brace after a matched header and its closing brace."""
    m = re.search(header_re, text)
    if not m:
        return None
    i = text.find("{", m.end() - 1)
    if i < 0:
        return None
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return text[i + 1:j]
    return None


def main():
    if not SRC.exists():
        print("check_scan_fail_clear: %s is missing" % SRC)
        return 1
    text = SRC.read_text(encoding="utf-8")
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    body = branch_body(text, r"if \(esp_wifi_scan_get_ap_records\([^)]*\) != ESP_OK\)")
    if body is None:
        print("check_scan_fail_clear: the failed-records branch is not in %s - the path this check holds is gone, "
              "so nothing was read" % SRC)
        return 1

    check("a failed records read clears the cached count", re.search(r"\bs_naps\s*=\s*0\b", body) is not None,
          "the previous scan stays visible to hb_hal_wifi_results")
    check("a failed records read clears the caller's count",
          re.search(r"\*count\s*=\s*0\b", body) is not None,
          "a caller reusing its count keeps the number from before")
    check("a failed records read returns an error, not HB_OK",
          re.search(r"return\s+HB_ERR\b", body) is not None and "return HB_OK" not in body,
          "HB_OK on a failed read says the scan succeeded")

    # The empty-result branch already clears and returns HB_OK on purpose: no records is a scan that worked.
    empty = branch_body(text, r"if \(esp_wifi_scan_get_ap_num\(&n\) != ESP_OK \|\| n == 0\)")
    check("the empty-result branch still clears and still returns HB_OK",
          empty is not None and re.search(r"\bs_naps\s*=\s*0\b", empty) is not None and "return HB_OK" in empty,
          "an empty scan is not a failed scan and must not start failing")

    print("check_scan_fail_clear: 4 properties read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
