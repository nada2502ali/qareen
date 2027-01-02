#!/usr/bin/env python3
"""A populated frame is not a frame that exists; it is a frame with the page's own words in it.

Q881: the four defence pages were photographed only in their empty state, because the harness never called the
promiscuous callback the radio drives. A frame that exists but draws the empty page would pass every check the sweep
already has - it is a valid frame of a valid state - so this reads the frame's own text and asks for the words the
populated state has to carry. The words are the page's, not a label invented here.
"""
import json
import sys

# page: the words a populated frame must carry, and why each one is there
REQUIRED = {
    # the vendor column reads a registry assignment, and the flag words are on the rows
    "neighbour": ["HPE/Aruba", "open", "WPS"],
    # a deauthentication burst is a finding, and the page says how many frames it counted
    "deauth": ["Deauth", "Broadcast / targeted"],
    # the twin: one name from two addresses
    "rogueap": ["twin"],
    # the storm counts new addresses in its window
    "storm": ["new"],
    # A6: the alerting row and the two sentences that keep the claim honest - the advertisement, not the person, and
    # the coverage line the page carries on every state
    "tracker": ["ALERT", "signal strength, not position", "advertisements only"],
    # A7: the camera rows with their tiers, the table's date and the coverage line that says what a radio sweep cannot
    # answer
    "surv": ["Hikvision", "High", "2027-01-01", "signatures only"],
    # A7: the radio this page could not take, said as a refusal rather than drawn as an empty room
    "surv-refused": ["refused", "signatures only"],
    # A7: frames heard and none of them a camera signature. The page has a measurement and nothing in it, which is a
    # different state from the empty frame (nothing heard) and from the alert (signatures in it).
    "surv-watching": ["heard 6 frame(s)", "no camera signature among them", "signatures only"],
    # A8: the drone's own ID, the operator position it broadcast, and the distance drawn as an estimate
    "drone": ["1596F3A2B7C94D01E5", "operator position broadcast", "estimate from signal strength",
              "no BLE side in this build"],
    # A8: the survey's broken case - the advert was seen and its message did not arrive in full. The row keeps the ID the
    # Basic ID message did carry and says what is missing, and the band still counts the drone it saw.
    "drone-incomplete": ["1596F3A2B7C94D01E5", "advert seen, message incomplete", "no BLE side in this build"],
    # A9: the three classes on the page with nothing in the air, and the coverage line that says what a legacy scan
    # cannot see. The empty frame must not read as an empty room either: it says what it heard nothing of.
    "spam": ["Apple Continuity", "Fast Pair", "Swift Pair", "no pairing offer of the three kinds",
             "legacy advertisements only"],
    # A9: the flood - 240 advertisements of the three pairing classes from 61 addresses in 20 s, 12 a second
    "spam-flood": ["240", "61 address(es)", "legacy advertisements only"],
    # A9: the same flood through a radio that listened for 8 of the 20 s. The counts are a floor, and the page says so
    # on the sentence the state is named for.
    "spam-degraded": ["listened for 8 of 20 s", "these counts are a floor", "41 address(es)",
                      "legacy advertisements only"],
    # A6: the state a page can reach and the record did not show. Once is a row with no alert; refused is the scan
    # saying why it did not run, which is the difference between an empty airspace and a scan that never happened.
    "tracker-once": ["Find My tag", "watch", "advertisements only"],
    "tracker-refused": ["the scan failed", "advertisements only"],
    # A5: a device row names the address it answered on; the two lines the page must carry whatever it finds are
    # there because they are what the page says it cannot see, and they only draw when the sweep has run
    "mynet": ["answers on", "no ARP read in this build", "silent devices not listed"],
}


# page: the words its band sentence must carry. The band is composed from the counts the page read, so it is where a
# capture that leaked into another page's evidence shows up: the first version fed forty storm addresses to every page
# and the neighbour band read "16 access points" about a capture that named seven.
BAND = {
    "neighbour": "7 access points",
    "deauth": "listening on",
    "rogueap": "home seen from",
    "storm": "40 new addresses",
    # the fixture answers three of the four addresses asked, and the band is composed from the counts the page read
    "mynet": "3 answered",
    # the fixture's three sightings are 31 minutes apart with a 12 dB change, and the band carries both numbers
    "tracker": "heard 3 times over 31 min",
    # one sighting is a row and not a following: the band says how many signatures and what the condition is
    "tracker-once": "1 tracker signature(s), none following",
    # two High rows (Hikvision and Dahua), one Medium (Tuya) and one Low (the default network name)
    "surv": "2 High, 2 Medium, 0 Low",
    "surv-refused": "refused: this device could not check the image it booted",
    "surv-watching": "heard 6 frame(s)",
    "drone": "1 drone(s) broadcasting an ID",
    "drone-incomplete": "1 drone(s) broadcasting an ID",
    "tracker-refused": "the scan failed, so nothing was heard",
    # A9: the window ran and nothing was in the air
    "spam": "no pairing offer of the three kinds in 20 s",
    "spam-flood": "240 pairing offer(s) of one kind from 61 address(es)",
    "spam-degraded": "listened for 8 of 20 s, so these counts are a floor",
}


def main():
    page, path = sys.argv[1], sys.argv[2]
    want = REQUIRED.get(page)
    if not want:
        sys.exit("check_populated: no requirement written for page %r" % page)
    rec = json.load(open(path))
    text = " ".join(t.get("t", "") for t in rec.get("texts", []))
    missing = [w for w in want if w.lower() not in text.lower()]
    if missing:
        print("check_populated: %s: %d string(s) drawn and no %s in the frame"
              % (page, len(text.split(" ")), ", ".join(repr(w) for w in missing)))
        return 1
    band = rec.get("say") or ""
    if BAND[page].lower() not in band.lower():
        print("check_populated: %s: the band reads %r and does not carry %r - the capture and the page disagree about "
              "what was fed" % (page, band, BAND[page]))
        return 1
    print("check_populated: %s: every required word drawn (%s), band %r" % (page, ", ".join(want), band))
    return 0


if __name__ == "__main__":
    sys.exit(main())
