# Defensive counterparts plan (branch khawf/attack-foundation)

## Why
The refused capabilities stay refused. Their defensive counterparts are the
work: detect interference, detect anomalous C2 behaviour, protect stored
secrets, and comply with region/power limits by design. Plus two branch
truth fixes: baseline proof JSON escaping, and IR target binding inside the
authorization record. Plus honest claim-debt reduction for the 17 BUILT
claims no host test names.

## Scope
1. `hb_interference`: pure passive classifier over RX metrics (noise floor,
   channel occupancy, frame/error rates, deauth rate, beacon survival).
   Classes: quiet, congestion, likely jamming, deauth attack, unknown.
   A finding states what one radio heard; it never claims intent.
2. `hb_c2detect`: pure passive logic over observed session/DNS summaries
   (beaconing periodicity, DNS entropy/length/rate, rare-port long sessions).
   Honest scope: an ESP32 passive monitor sees metadata summaries fed to it,
   not payloads; the classifier says so in its result caveat.
3. `hb_vault`: sealed secret storage. ChaCha20-Poly1305 (RFC 8439) with a
   caller-supplied 32-byte key from the trust chain; no key means fail
   closed. Entries carry expiry (short retention), purge on expiry, and
   zeroization on delete/purge. No plaintext at rest in any code path here.
4. `hb_region`: regulatory policy by design. Known domains with channel
   sets and TX power caps; unknown domain fails closed to the most
   restrictive set. HAL channel set consults the policy; power cap is
   exposed for every TX path to clamp against.
5. Baseline proof escaping: `\u00NN` for control/non-ASCII and `\/` handling
   that stays valid JSON, with a test naming an SSID containing `/` and a
   control character.
6. IR authorization record carries the target descriptor it authorized, not
   only the outcome record. C15 stays STUB.
7. Claim debt: name claims in suites that genuinely prove their logic;
   downgrade hardware-dependent BUILT claims that cannot be proven here to
   STUB with the exact blocker recorded. No capability removed; labels only.

## Non-goals
- No jamming, reverse shell, plaintext credential, or region-bypass code.
- No merge (not this branch owner's responsibility), no license change,
  no change to the inherited test name (decision pending).
- No claim upgrade without a naming test; no hardware claim from host tests.

## Acceptance
- New host suites pass; existing detect/rsn/ir suites still pass.
- check_caps ceiling shrinks with the debt; check_console/srcset green.
- Commit messages state ESP-IDF/hardware not verified here.
