# THE CARD AND THE TERMINAL: study, plan, critical review

Queue item 25. The phase-4 feature: keyboard input in the Terminal on keyboard boards - built and gated at `e40d064`,
where `typed_proof.sh` runs `HB_BOARD=t-deck HB_TYPE=hello` and requires the field to hold `hello` - a card read on first
insert with the erase behind a yes, the device recognising its own card, a sealed form, and the filtered tool library
with every refusal recorded. Item 25 says four questions have to close in `docs/DECISIONS.md` before any code: key
storage on a part with no secure element, what happens when the card fills mid-write, how the library is signed and
updated, and whether the sealed form is this product's own container or a filesystem-level scheme.

This document measures the tree against those four, puts each one in front of the owner's delegate with a
recommendation and what the alternative costs, and records one finding that changes item 16: the management token is
already out of the URL.

## What the tree has, measured on 2027-01-02 at f7b49010

- **A capture format with a refusing reader.** `hb_store.h` defines the QCAP container - magic, version, a name bounded
  at 32 bytes, a payload bounded at 4096 - and its decoder rejects trailing bytes, unknown versions, impossible lengths
  and a payload whose hash does not match. The format comes before the radios on purpose: a decoder with no file is a
  demo.
- **A sealed container and the key behind it.** `hb_seal.h` seals `len` bytes under a named key with a random nonce
  (magic, version, key_id, plaintext length, digest) and `hb_seal_key_read()` reads the eFuse HMAC key, purpose 8,
  refusing in a fixed order: no block carries `ESP_EFUSE_KEY_PURPOSE_HMAC_UP` is UNPROVISIONED, an empty block is
  UNPROVISIONED, a read-protected block is READ_PROTECTED before the read is tried, a failed read is READ_FAILED, and a
  read that returns all zeroes is UNPROVISIONED - "a zero key that seals happily is the failure that looks exactly like
  success". Nothing in that file writes an eFuse, and `check_seal_key.py` refuses the gate if a write appears.
- **A transfer surface whose token is already out of the URL.** `hb_web.c:24` reads the token from the `X-Qareen-Token`
  request header, with no fallback to the query string - the comment records the closed finding and why a fallback would
  be the defect. An empty expected token never matches, so a boot that minted no secret refuses everything.
- **An on-device listing.** `app_files.c` draws the capture directory with names shortened for the panel, a count row
  when the listing is longer than the page, and its own empty and absent states.
- **A terminal whose typed path is proved.** `typed_proof.sh` drives `HB_TYPE` and requires the field to hold the text
  at three poll costs, and `typed` is in the fast set.

## What the tree does not have, measured

- **No browser path to the card.** The served page at `/` is instructions: it says in words that the token is not in
  the links and gives a `curl -H 'X-Qareen-Token: ...'` example. A browser navigating to a URL cannot set a header, so
  today there is no way to fetch a capture from a phone or a laptop with a browser at all. The token fix closed the leak;
  it did not open a door for the person who has no terminal.
- **No card-full branch.** Searching the component sources for `ENOSPC`, "no space", "card full" and "disk full" returns
  nothing: a write that runs out of space fails at the filesystem layer and nothing above it says what happened.
- **No tool library.** There is no signed index, no update path, and no filtered library of tools on the card.
- **No record of a card insert or an erase decision.** The card effects exist (`CARD_WRITE`, `CARD_READ`, `CARD_LIST`)
  and the transfer page records them; nothing records the card being recognised, mounted, or erased.
- **No second trust root for content.** `hb_manifest` verifies the image the device booted; nothing verifies a file the
  device did not build.

## The four decisions, with a recommendation and what the alternative costs

**1. Key storage on a part with no secure element. (Escalated: this one is a promise, not a shape.)**
*Recommendation:* keep the eFuse HMAC key, purpose 8, read-only, and make the promise precise in the page's own words:
the key is burned once, never leaves the part through this product, and the product refuses to seal anything until a
key is present. The promise a reader is owed is "this device cannot tell you the key, and cannot work without one", not
"the key cannot be read" - an HMAC_UP key block that is not read-protected is readable by code running on the part, and
provisioning is parked (Q405), so the honest sentence names the read-protect bit as the condition.
*Cost of the alternative* - a key derived from the device's MAC or from a value in flash: the key travels with the card
or the firmware, and "sealed" becomes "obfuscated". A secure element would settle it and is not on the board.

**2. The card filling mid-write.**
*Recommendation:* every capture is written under a temporary name, the file is closed and the directory is synced, and
only then is it renamed to its final name; an `ENOSPC` at any point removes the temporary and records a finding naming
the capture and the free space. The final name never exists for a partial file, which is the property a reader of the
listing depends on.
*Cost of the alternative* - writing straight to the final name: a card that fills mid-write leaves a capture the listing
shows and the decoder rejects, and the operator has no way to tell a truncated capture from a corrupt one. Item 41 (FAT
gives no directory fsync) is the same family and is why the sync is named separately from the close.

**3. How the tool library is signed and updated.**
*Recommendation:* the same shape as the image - a signed index listing the library's files with their digests, verified
by `hb_manifest`'s existing verifier before any file is offered - so there is one trust root and one refusal path, and
an unsigned library is refused by name rather than filtered quietly.
*Cost of the alternative* - a second key: a second root to provision, a second set of failure modes, and a device that
can be taught to trust content by two different ceremonies. The other alternative, no signature at all, makes the
library the one thing on the card that can be replaced by anyone holding it.

**4. The sealed form: our own container, or a filesystem-level scheme.**
*Recommendation:* `hb_seal`'s container for artefacts, plaintext metadata beside it - which is what item 25's own text
already decides - because the device's decoder is the only reader and a container it owns is one it can refuse
correctly. A capture is sealed when the operator asks for it, and the listing marks which files are sealed.
*Cost of the alternative* - a filesystem-level scheme (an encrypted volume on the card): the card stops being readable
by anything else, which is a promise the product has not made and cannot keep on FAT without a second driver; and a
volume that fails to mount takes every capture with it, where a single sealed file fails alone.

## Item 16, corrected: the token is already out of the URL

Item 16a's premise - "the management token is a permanent secret that travels in a URL" - is no longer true of the tree:
`hb_web.c:24` reads `X-Qareen-Token` and refuses a request that carries no header, with no query-string fallback. What
remains is the other half of the owner's decision: a browser cannot set a header on a navigation, so the replacement has
to work in the browser the owner actually uses. The options are a page that performs the fetch itself and sets the
header, a one-time code exchanged for a session cookie, or a token in the fragment (never sent to the server, read by
the page's own script). The recommendation is the one-time code: it is the only one of the three that does not put the
permanent secret into the page at all, and it survives a browser with JavaScript disabled only by failing loudly.
The case that goes red: a request whose token appears in the query string must be refused, and the check must show the
old path is dead rather than merely unused.

## The browser path, decided and specified

The token is already out of the URL (`hb_web.c:24`, enforced by `web-tokens` and `web-token-transport`). What does not
exist is a way for a browser to present it, and the mechanism is now fixed by the owner's delegate: a **one-time code
exchanged for a session**.

- **The code** is minted on the device, shown on its own screen, six characters from the same alphabet the access
  point's password uses, and it lives for two minutes or one use, whichever comes first. It is not the management token
  and cannot be used as one: it is a claim that the person holding the screen is in the room.
- **The exchange** is a `POST /session` whose body carries the code and nothing else. A code that matches, has not been
  used and has not expired is answered with `Set-Cookie: qsession=<random 32 hex>; HttpOnly; SameSite=Strict; Path=/`,
  and the code is burned whether the answer succeeds or not - a code that survives a failed attempt is a code an
  attacker can guess against.
- **The session** is held in RAM with the boot, never written to the card or to config, and checked by the same shape as
  `token_ok()`: a fixed-length compare against the live value, with an empty session never matching. It expires after
  thirty minutes of no request, and a reboot clears every session, which is the honest cost of not persisting it.
- **The existing path stays.** `X-Qareen-Token` still works for `curl` and for anything scripted, unchanged; the session
  is a second door to the same handlers, not a replacement. Both are recorded as the authority they are, so the chain
  can say which door a card read came through.
- **What a browser does with it:** open `http://192.168.4.1/`, type the code from the screen into one field, and the page
  performs the exchange and then fetches with the cookie. No JavaScript is required for the exchange itself if the form
  posts and the answer is a redirect; the listing then needs only links.

The cases that go red: a code reused twice is refused the second time; an expired code is refused; a session after a
reboot is refused; and a request carrying a token in the query string is still refused by the existing transport gate,
which this work must not weaken.

## Plan, in the order the dependencies allow

1. **The browser path** (item 16's remainder): a page that exchanges a one-time code for a session, the session checked
   by the same `token_ok` shape, and a check that refuses a query-string token.
2. **The card-full branch** (decision 2): temporary name, sync, rename, and a finding on `ENOSPC`.
3. **The card recognised on insert, and the erase behind a yes** (item 25's own list): a mount state, a first-insert
   read, and an erase that requires the yes and records it.
4. **The sealed form** (decision 4): `hb_seal` over a capture, the listing's sealed mark, and the plaintext metadata.
5. **The tool library** (decision 3): the signed index, the verifier, the filtered list, and a refusal recorded for
   every entry the filter drops.

## Critical review

- **A card is removable, and that is the threat model.** Anyone who takes the card has every capture on it; sealing is
  what makes that survivable, and it is only as good as the key decision. A page that says "sealed" without the key
  being present would be the worst state, so sealing refuses rather than falling back to plaintext.
- **The browser path is the one people will use**, and it is the one that does not exist. Curl instructions are a
  developer's door, not an operator's.
- **The terminal's typed path is proved on the host and not on glass.** `typed_proof.sh` drives a fake keyboard; the
  card half of item 25 is a real keyboard on a real board, which is a row like every other device-only proof.
- **The library is the only thing on the card that executes anything.** Its signature is not a nicety; it is the line
  between a data file and a tool.

## What ships, and what this document is not

This document ships alone. It answers nothing by itself: the four decisions are the owner's, and the work that follows
each one is named above in dependency order. What it does establish, measured rather than assumed: the capture format
and the sealed container exist, the eFuse key path exists with its refusals, the token is already out of the URL, and
the browser path, the card-full branch, the sealed-capture flow and the library do not exist.

## What the page must tell the operator it cannot do

- "a capture on this card is readable by anything that reads the card, until you seal it" - the state before sealing.
- "sealing needs the device's key; this device has none, so nothing can be sealed" - the UNPROVISIONED state, named.
- "the card is full: the capture was not written" - the card-full state, once decision 2 lands.
