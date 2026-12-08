# Defense RSN and findings plan

## Why

The retained-findings mirror now keeps what the rules decide, but the shipped
raw-frame path still loses security facts before the rules see them:

- every RSN network is classified as PSK, including enterprise AKMs;
- SAE alone is treated as WPA3 transition mode;
- a privacy-bit beacon with no RSN element is classified as open instead of
  WEP;
- a deauth finding cannot use PMF state learned from that BSSID's beacon;
- rule latches and millisecond windows do not reliably re-arm after expiry or
  counter wrap;
- retained findings can be drawn, but have no bounded text form a console or
  evidence writer can consume without inventing a second format.

## Scope

1. Parse RSN AKM categories from the standard OUI only: PSK, enterprise, SAE,
   and OWE. Derive transition mode only when SAE and PSK are both advertised.
   Record WEP cipher suites without treating an unknown vendor suite as a
   standard one.
2. Classify raw beacons through one shared path used by the detection engine
   and Defense Center, including WEP privacy-bit fallback.
3. Correlate deauth/disassoc findings with recent PMF state for the same
   BSSID. PMF-required remains a blind, no-confidence finding.
4. Make deauth, beacon, probe, and SSID ageing windows wrap-safe and able to
   fire again after a burst expires.
5. Add a bounded, escaped findings formatter. It reports retained findings,
   total, overwritten count, rule, severity, confidence, count, channel,
   BSSID, SSID, and blind state. Truncation is explicit in the return value.
6. Add host vectors for every behavior above. No claim changes: host tests do
   not prove radio reception, ESP-IDF build, or hardware behavior.

## Non-goals

- No transmit path and no change to refused capabilities.
- No license change.
- No evidence-card write in this increment; the formatter is the pure record
  body a later gated export can write without reparsing screen text.
- No merge of main into this branch while the touched defense files are
  unchanged on main; re-check heads immediately before each push.

## Acceptance

- `test_rsn` and `test_detect` pass with the new vectors.
- `check_caps.py` and `check_callers.py` do not regress.
- Changed application/HAL-adjacent files pass a host syntax check where the
  local tree permits it.
- Commit messages state that ESP-IDF and hardware were not verified here.
