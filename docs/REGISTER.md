Qareen register - open rows
measured at 15470fa (counted from the rows below at that commit): 91 open, 2 closed
basis: absent = the code is not there | unreachable = the code is there and no path reaches it | measured = a number from a probe | read = a line read and quoted
@commit = the commit the row was last measured at. unknown = the row names no commit and predates f5413be, so treat it as older than the code around it.
Q220 | open | measured@a351453 | every web refusal answers 401, including "file transfer is off"
Q266 | open | read@unknown | the strip knob HB_STRIP_NO_SIM is never set by the sweep
Q267 | open | read@unknown | three refusal accessors still sit on the callers baseline
Q271 | open | measured@a351453 | the fit still records a change on a state-hidden item (compact step); closure: owner_hidden=1 at the final refit
Q279 | open | read@unknown | every log line fsyncs inside the mutex, on the evidence card
Q284 | open | read@unknown | two of the three geometry failures never reach the note
Q285 | open | read@unknown | the lockout backoff arithmetic is asserted; its wiring is not
Q286 | open | measured@unknown | the note is set, the sink says it is bound, the frame draws nothing
Q298 | open | read@unknown | a failed log open is silent and the page says "persist: on"
Q302 | open | read@unknown | three provenance fields are written and read by nothing
Q303 | open | measured@unknown | the files page is closed on one surface and open on two of three
Q308 | open | read@unknown | the claims text says nothing verifies a chain; the tree disagrees
Q312 | open | measured@d630462 | scope-token.md gives three coverage figures and none matches the tree
Q313 | open | read@unknown | LAYOUT.md lists sweep rules that do not run
Q316 | open | read@unknown | C30's Why says a scope cannot be created from inside one
Q317 | open | read@unknown | FAILURE-CHECKLIST marks the web interface protected on a false premise
Q318 | open | read@unknown | FAILURE-CHECKLIST counts capabilities the tree does not have
Q319 | open | read@unknown | FEATURE-INVENTORY lists Mission functions that do not exist
Q320 | open | read@unknown | lock state save discards all three write results
Q321 | open | read@unknown | a scope's lifecycle leaves no record
Q322 | open | read@unknown | record_decision() is defined where nothing outside can reach it
Q323 | open | read@c4b82bb | the tracked repo graph still names the old record key
Q324 | open | measured@c4b82bb | settings permission labels are drawn under the wrong chips
Q325 | open | read@unknown | detect reset clears the baseline with no gate call and no record
Q326 | open | read@unknown | the twin-baseline rule can never fire: its setter has no caller
Q327 | open | read@unknown | the console help lists detect reset as gated and recorded
Q328 | open | read@unknown | the PIN proof for lock clear lives in its only caller
Q329 | open | measured@unknown | check_console.py claims three checks and runs one
Q332 | open | read@8a682b3 | the Spleen correction reached the docs and not the theme
Q333 | open | unreachable@f5413be | hb_console_line is written and has no caller in any harness
Q334 | open | read@unknown | the mutation suite never asserts a refusal string
Q335 | open | read@f5413be | the CBMC harnesses sit outside the compile gate
Q336 | open | read@f5413be | three state changes with neither a gate call nor an evidence record
Q337 | open | measured@unknown | 13 of the 15 state-changing calls were silent before the check tightened
Q338 | open | read@unknown | the CBMC token stub never writes the out-parameter
Q339 | open | measured@unknown | token span_ms overflows when the token carries no session cap
Q340 | open | measured@unknown | the board selector maps CONFIG values to array indices
Q341 | open | measured@unknown | hb_manifest_gen.c was hand-edited and nothing regenerates it
Q342 | open | measured@unknown | sub-GHz capability names SX1262 where the profile has none
Q343 | open | measured@unknown | s_host is the harness's board table, not the device's
Q344 | open | read@unknown | hidden networks are switched off in the scan config
Q345 | open | measured@f5413be | three figures in CLAIMS/C05 that the tree contradicts
Q346 | open | measured@f5413be | RECOVERY lists 7 of the 14 console commands
Q347 | open | read@unknown | RECOVERY says erase-flash clears the case id; it is not persisted
Q348 | open | read@f5413be | RECOVERY's hazard note is stale and cites the wrong M2
Q349 | open | measured@f5413be | erase-flash destroys the evidence it says it preserves
Q350 | open | measured@a351453 | the band lights radio glyphs from state, never from the owner it names
Q351 | open | read@a351453 | a refused START is silent on screen
Q352 | open | measured@a351453 | a refused token install is invisible on the screen that offers it [amended pass 111: five instances; app_ble.c:19 draws "No devices seen yet" after a refused acquire, a false statement rather than an omission]
Q353 | open | read@a351453 | the inbox upload records a card write the gate never approved
Q354 | open | measured@a351453 | a refusal the operator cannot see is a log entry, not a refusal
Q355 | open | measured@a351453 | the sweep never sets HB_HOLD_RADIO, so its 0-failed cannot see the band
Q356 | open | measured@a351453 | a frame can be rendered for a panel no board has
Q357 | open | unreachable@a351453 | the baseline effect and its setter are declared and connected to nothing
Q358 | open | measured@a351453 | the queue document cannot be counted one way (37 headers, 31 highest number, 3 done)
Q359 | open | read@a351453 | the management token is permanent: one writer, no rotation, no expiry, and now a gate authority
Q360 | open | read@a351453 | the class: a record true when written may mislead when read; one closure per effect
Q361 | open | measured@a351453 | the console PIN gate covers the gated writes and not `detect reset`, which also records after acting
Q362 | open | measured@a351453 | the rules window on a millisecond counter that wraps at 49.7 days: a 4.6h-old burst becomes a fresh ALERT (count=101 where the truth is 3), and 0 as a sentinel fires one burst six times
Q363 | open | read@a351453 | the "Out of scope" figure on Mission Center counts the recon page's own demo calls, and an unconfirmed scope is never counted
Q364 | open | read@a351453 | every app start hook returns HB_OK, so the device reports a monitor running that never started and the launch refusal path has never executed
Q365 | open | read@a351453 | Settings discards hb_config_set_i32's result: a failed preference write has no channel to the operator
Q366 | open | measured@a351453 | hb_config has no suite and the only implementation any test runs is a RAM map: the NVS read-back has never round-tripped
Q367 | open | measured@a351453 | the console and the scope module have never been compiled together; each is tested against a stand-in for the other, so the install-failure branch and any non-zero effects mask are dead
Q368 | open | measured@a351453 | the app manager has no unit suite; the render harness asserts its lifecycle but cannot reach the permission, scope, start-failure or crash branches
Q369 | open | read@a351453 | an unreadable chain state is treated as empty by the writer, which then overwrites it; the write returns HB_OK
Q370 | open | read@a351453 | the pre-write length bound measures a record 36 characters shorter than the one it bounds (filename vs fname, time_unix and monotonic_ms as 0), and the authoritative length check runs after the artifact write; two separable defects, neither reachable at today's version strings (346 of 512)
Q371 | open | read@a351453 | a chain.sig that is on the card and shorter than 5 bytes is reported as no checkpoint at all, and the read is never length-checked
Q372 | open | read@a351453 | a wall token that also carries a session cap is enforced at both bounds but displayed and held at the cap alone, so the screen shows the later end while the gate refuses at the earlier one
Q373 | open | read@a351453 | the transfer switch discards the config write result and its "read-back" proof reads the RAM copy it just set, so a switch that did not persist reports a green proof and reverts at the next boot
Q374 | open | read@a351453 | the join stores sta_ssid and nothing reads it; the join state is RAM-only and the accessors that would report it have no caller, so a join does not survive a reboot and no surface says so
Q375 | open | read@a351453 | a case change discards both config write results and returns HB_OK, so a case that did not persist is reported as done and the next boot files records under the previous case
Q376 | open | read@a351453 | hash_file ignores the sha results and never checks ferror, so a card read error becomes a digest of the bytes that arrived and verify reports a tamper claim
Q377 | open | read@a351453 | chain_load accepts a head shorter than 64 hex characters as parsed, so a truncated state file loads as valid and verify reports a head mismatch instead of an unreadable state
Q378 | open | read@a351453 | a failed sha256 start still records the upload with an empty digest and a true proof, so the record asserts a hash it never computed
Q379 | open | read@a351453 | the artifact count on the mission screen and the console is a RAM counter zeroed at boot and at a case change, so a rebooted device shows 0 artifacts for a case whose chain says N
Q380 | open | read@a351453 | hb_result_str (hb_types.h:191) and hb_label_needs_two (hb_toolkit.h:51) are declared in public headers and defined nowhere; a caller compiles and fails to link
Q381 | open | read@a351453 | hb_claim_t is an enum in hb_claim.h and a struct in hb_claims.h, so no translation unit can include both; the claim-level mapping and the claim register can never meet
Q382 | open | read@a351453 | hb_console.h says the one command that changes the device needs the PIN; the code requires the PIN only when one is set, and scope, reboot and the radio switches all change the device
Q383 | open | read@7e3afa1 | hb_config_init erases the whole NVS partition on a version change or a full partition, silently removing the PIN, the grants, the case id, the AP secrets and the per-case high-water rollback counts
Q384 | open | read@7e3afa1 | qareen_start discards hb_config_init's result, so a device whose config layer failed to open boots with defaults everywhere and says nothing
Q385 | open | read@7e3afa1 | hb_lock_clear discards both config writes, clears RAM and returns HB_OK, so a failed write leaves the PIN in flash while the device reports it removed
Q386 | open | read@7e3afa1 | the lock console read-back proofs read hb_lock_is_set(), the static the write just set, so they can only confirm themselves
Q387 | open | read@7e3afa1 | the capture format in hb_store.c is compiled in and unreachable; the captures the device writes do not use it, so the code reads as a claim that capture files are checksummed and power-safe
Q388 | open | read@7e3afa1 | wifi_up is set once from a HAL function that never answers UNAVAILABLE, so the status strip's WiFi dot is always lit and the SNTP gate never gates; no association state exists in the tree
Q389 | open | read@7e3afa1 | no timezone is ever set, so the clock shows UTC and nothing on the screen or in the record says which zone it is
Q390 | open | read@e9217a8 | an unreadable legacy chain state is replaced by an empty chain and deleted, then the write returns HB_OK - Q369's consequence through the pre-Q209 branch
Q391 | open | read@9798089 | hb_app_refusal() has no caller, so the resource sentence Q364 added is built, logged and never drawn; the refusal page shows the chip and the axes line
Q392 | open | read@9798089 | hb_proto.h promises that an unverified protocol cannot make a capture PROVEN; nothing reads the verified flag and the codec has no firmware caller
Q393 | open | read@bb1064d | the boot fault sentence is 756 px wide in a 158 px line, so the operator reads "the settings store did no..." - the loss is cut off on every 170 px board
Q394 | open | read@95d4d2f | verify's CHAIN_UNREADABLE sentence names the case-directory copy as good even when that copy is the unreadable one
Q434 | closed | read@15470fa | hb_trust_init's store_parsed test is "(pem empty) OR (fingerprint set)", so a store that kept the fingerprint and lost the key is never CORRUPT and falls through to the first-use path the file's own header forbids; fixed at this commit: the two halves agree or the store does not parse
Q435 | closed | read@15470fa | chain_scan calls the card unreadable when cases/<id>/captures cannot be opened, and nothing creates that directory until an artifact is written, so a card that has never captured is NO_CARD and every trust path refuses with "insert that card and try again" on a device that just read trust.pem and token.qrt off it; fixed at this commit: a missing captures directory is an empty chain, and the card is unreadable only when its root cannot be opened
