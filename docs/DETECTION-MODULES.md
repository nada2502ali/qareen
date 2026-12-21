# The ten detection modules: what exists, what consumes it, what it can fail on

Status: a record, not work. The row this describes was frozen by his instruction on Dec 11, 2026 and stays
frozen. Nothing here is an order to build anything. It exists because the list of ten lived only in the work
order and never in a document on main, so anyone reading the tree could not tell what had been approved from
what had been written.

The list is his, from the work order of Dec 8, 2026 12:43: jam detection, channel analysis, dual-band
analysis, Wi-Fi spectrum, NRF24 spectrum, sub-GHz spectrum, sub-GHz waterfall, sub-GHz listen, AP info,
passive BLE scanning. Three constraints came with it: written in the tree from protocol behaviour rather than
copied from Bruce, which is AGPL-3.0 and would make Qareen AGPL (his decision, and one he has not made);
built after Q353, which defines the per-effect table and the authority declaration; and each capability
carries a signal it can fail on.

Measured at `f6b5f5f3`. "Consumer" is the file that draws or calls it. "Fails on" is the case the code
itself names.

| Module | Code exists | Consumer | Can fail on |
|---|---|---|---|
| Jam detection | No | None | Nothing; not written |
| Channel analysis | Partly, in `apps/app_wifi.c` | The Wi-Fi page's channel chart, which counts access points per channel from scan results | A scan that returned nothing. The chart counts access points, so an empty channel and a channel nobody scanned look alike |
| Dual-band analysis | No | None. No 5 GHz radio anywhere in the tree, and "dual" occurs only in `ui/screen_home.c` copy | Nothing; not written. The Dec 14 assessment judged it marketing, and the tree agrees |
| Wi-Fi spectrum | No | None. "Spectrum" does not occur in `components` | Nothing; not written |
| NRF24 spectrum | No | None. "Nrf24" does not occur in `components` | Nothing; not written |
| sub-GHz spectrum | No receive path | `apps/app_subghz.c` | The page says so: "no receive path in this build", and `hb_hal.h` has no tune call to fail on |
| sub-GHz waterfall | No | `apps/app_subghz.c` | Same |
| sub-GHz listen | No | `apps/app_subghz.c` | Same |
| AP info | Yes, in `apps/app_wifi.c` | The Wi-Fi page's access point list: RSSI, SSID and channel, sorted by any of them, with the count being the number of rows drawn | A scan that did not start (Q725), and an empty result, which the page shows as empty rather than as nothing found |
| Passive BLE scanning | Yes, in `apps/app_ble.c` | The BLE page: count, elapsed time, one row per advertiser with its dBm. It has no connect path and no pairing path | A scan pressed while one was running (Q725: the page drew "LAST SCAN n S" over a live scan, and the next press answered "Scan did not start" about a scan that had never started) |

Counts, with their populations: of the ten, two are written and have a page behind them, one is partly written
(a per-channel access point count, not a measurement), and seven are not written. Of the seven, one has a page
that says so on the glass and six have nothing at all.

## Two different problems, and they are not the same answer

Seven not written is a plan that has not been executed. That is a decision for him.

`hb_interference` and `hb_c2detect` were written and connected to nothing, on main and on the branch, and
`hb_c2detect` was never on the list. That is work that happened and connects to nothing. Both came out of main
in `847caada` and stay on `khawf/attack-foundation` until the app that uses them exists.

## The pattern worth keeping

The sub-GHz page is the best thing in this list. It says "NO MODULE ON THIS BOARD - NOTHING TO TUNE", "NO
RECEIVE" and "NO SEND" on the glass, and its source carries the same boundary: the module is there and the
receive path is not. A capability that is not there says so instead of pretending. That is the rule his Dec 8
constraint set, working, and it is what the other seven should look like when they are built, rather than
something to fix.

## Notes for whoever builds channel analysis properly

Two things this measurement turned up, recorded here because they are the shape of failure that matters for a
detection page:

- The channel chart counts access points per channel from scan results, so it cannot tell an empty channel from
  a channel nobody scanned. A count is not a measurement. Building channel analysis means measuring something
  the radio returns about the channel itself, not counting what happened to be heard on it.
- Q725, the scan-still-running defect, is fixed on both the Wi-Fi and BLE pages and carries its comment in the
  source. It is named here so the next page that runs a scan does not find it again.
