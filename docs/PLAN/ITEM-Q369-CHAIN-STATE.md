# Q369 closed: an unreadable chain state is overwritten by the writer, and the write returns HB_OK

Status: implemented. Register row Q369 closed, read at `a351453`.

## 1. What was there

`hb_evidence_write()` called `chain_load()` in the middle of the record - after the artifact had been written and
renamed into place and after its metadata record had landed. `chain_load()` leaves the chain at count 0 with a zero
head when the state file opens and does not parse (`s_chain_unreadable`). The append then succeeded over that empty
chain, `chain_save()` wrote a fresh state naming one record over the unreadable file, and the function returned
HB_OK. The card ended with one record, its chain state naming only that record, and the previous chain gone - with a
success code and nothing on the glass to say so.

`verify` already had its own verdict for this state (`HB_ERR_CHAIN_UNREADABLE`, Q225 closed). The writer had no idea.

## 2. The fix

The state is loaded at the top of the writer, before the metadata-length check, the space check and the artifact
write. If it is unreadable the record is refused with `HB_ERR_CHAIN_UNREADABLE`, nothing is created, and the state
file is left byte-identical - a card a person can repair keeps everything it had.

Why not rebuild the state from the artifacts and the index, which is the obvious alternative: the chain is what
proves the artifacts are the ones that were written, in that order. The index lives inside the case directory a
rollback removes, and a chain rebuilt from what is on the card now agrees with whatever is on the card now - the
exact property someone with card access wants - and afterwards a rebuilt chain cannot be told from a forged one. A
refusal is recoverable by a person holding the card; a rebuild is not detectable. That reasoning lives in the code,
next to the refusal, because the next person to see a refused record will wonder.

## 3. The failing direction, in the tree

Three checks in `host/tests/test_evidence.c`, case `CASE-9006`, were red on the pre-item tree and are the record of
the defect: the write returned HB_OK instead of the refusal, the unreadable state was replaced (byte comparison
against a saved copy), and an artifact was created for the refused record. All three pass now.

One check was wrong when first written and is worth recording: it asserted the count stayed at 1, but the count is
carried by the state that is unreadable, so it reads 0 - which is precisely why the record must be refused. The
assertion now says that instead of pretending the count is intact.
