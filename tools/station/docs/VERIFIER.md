# Checking a Qareen case

You have been handed a record from a Qareen device and asked to accept it. This is
what to do, and what the result means. It assumes nothing about us and nothing about
our code.

Read the last section first if you only read one. A pass is a narrow statement, and
most of the ways this goes wrong are ways of reading it as a wider one.

## 1. What you should have been given

One file, ending in `.qpkg`, and nothing else needs to travel with it. Open it with
any zip tool and you will find:

| inside it | what it is |
| --- | --- |
| `case.qcase` | the records themselves, exactly as the device wrote them |
| `station.pub.pem` | the public half of the key the examining station signs with |
| `receipts/*.json` | the station's signed statement about this case |
| `manifest.json` | a list of the files above with a hash of each |

The station's private key is never in it and never leaves the station. If someone
sends you a private key, here is exactly what to do, and it is worth reading twice
because it is the one instruction you may have to follow while someone is waiting:

1. Do not run the tool on it. Do not open it in a text editor to look. A private key
   that has been copied around is a key that is already out of control, and nothing
   you can check about it makes it safe.
2. Do not forward it, to us or to anyone else, and do not copy it anywhere. Sending
   it on spreads the problem and puts you in the position of holding someone else's
   key.
3. Tell the issuer that it arrived, which file it came in, and how it reached you.
   That is the fact they need: a key left its station, and they have to replace it.
   Do not send the key back to prove it; naming the file is enough.

A private key arriving at your door is not a mistake in the package. It is a mistake
by whoever sent it, and the only useful thing you can do is tell them.

## 2. What you must already hold, and it is exactly one thing

**The station's fingerprint.** Sixty-four characters, a hash of the station's public
key, printed by the station when the key was created and written on the provisioning
record for the device.

Get it from a channel that is not the package. Read it off the paper that came with
the device, or ask the operator over the phone, or look it up in the register they
gave you. What you must not do is take it out of the package you are checking: a
package that supplies its own anchor proves only that it is consistent with itself,
and anyone can make a consistent package.

Everything else you need is inside the package or is your own judgement.

You also need the checking tool, `qareen-station`. It is given to you by whoever
issued the case, or built from their published source. It needs Python 3.10 or newer
and the `cryptography` package. You run it as:

    python3 -m qareen_station <command>

Ask the issuer for the tool and for the fingerprint by two different routes if you
can. The tool is the thing that does the arithmetic; the fingerprint is the thing
that decides whose arithmetic you are accepting.

## 3. The commands, in order

**Step one. Check the case.**

    python3 -m qareen_station verify case.qpkg --expect-fingerprint <the 64 characters>

You will get a report listing every check, including the ones that could not run and
the reason for each. The last line is a verdict.

If you leave out `--expect-fingerprint`, the tool refuses and tells you why. That
refusal is the point: a package that verifies on its own is not evidence.

**Step two, if the device was reported lost or stolen.** Ask the operator for the
current revocation list, then:

    python3 -m qareen_station verify case.qpkg \
        --expect-fingerprint <the 64 characters> \
        --revocations revocations.json

Without a list, the tool reports that check as not run. It never reports it as a
pass, because a case sealed last year cannot know about a theft reported last week.

**Step three, when the operator also sent a device certificate.** This is the
document that ties the device's name to a key it holds:

    python3 -m qareen_station verify case.qpkg \
        --expect-fingerprint <the 64 characters> \
        --device-cert cert.json \
        --revocations revocations.json

With the certificate, the tool can check that the device itself signed the record,
not only that the station looked at it.

## 4. What the verdicts mean

The tool exits with a status your scripts can use, and prints a line for each check.

| exit | verdict | what it means for you |
| --- | --- | --- |
| 0 | PASS | no check failed. Read section 5 before you conclude anything. |
| 1 | FAIL | at least one check failed, and the report says which and why. Do not accept the record. |
| 2 | refused | the tool did not run at all: most often no fingerprint was given. Nothing was checked. |

Each check line carries one of four words:

- **PASS** the check ran and the case satisfies it.
- **FAIL** the check ran and the case does not satisfy it. The line says what
  disagrees, with the byte position and the field when the problem is in the file
  format, so you can quote it back to the operator.
- **WARN** the check ran and found something worth knowing that is not a failure. A
  case in an older on-card layout warns; a record with no wall clock warns.
- **SKIP** the check could not run, and the line says why. **A skipped check is not a
  pass.** If the reason is something you were supposed to be given, ask for it.

Adding `--strict` turns every skip into a failure, which is what you want if your
reason for checking is that you cannot afford to accept something unexamined:

    python3 -m qareen_station verify case.qpkg --expect-fingerprint <...> --strict

## 5. What a pass does not prove

This is the important part.

**A pass does not mean the device was honest.** It means these bytes are the bytes
the device signed, that they agree with each other, and that the station saw them at
the time it says. A device can record a true thing or a false one; this checks which
bytes were recorded, not whether the world matched them.

**A pass does not prove the records were not edited before the station saw them.** It
proves they were not edited after. The station's receipt fixes the case at a moment;
what happened to the card before it reached the station is what the device's own
signature covers, and only if you have the certificate from step three.

**A pass does not prove nothing was left out.** The count in the station's receipt
catches a case that comes back shorter than the station has seen before, which is why
step one matters even for a case that looks complete. It cannot catch records that
never reached the station at all.

**A pass does not prove the device is still in good standing.** Standing is step two.
A case can be perfectly valid and come from a device revoked the next day; then the
records are a true account of what happened before the revocation, and not evidence
of anything after it.

**A pass does not prove the tool is honest.** You are running the issuer's program on
the issuer's package. If the issuer wanted to deceive you and controlled both, no
amount of checking inside the tool would catch it. That is why the fingerprint comes
from elsewhere, and why the strongest arrangement is a tool from a party who is not
the one presenting the case.

## 6. When to refuse to conclude anything

Refuse to draw a conclusion, and say why, in each of these cases:

- **No fingerprint from outside the package.** Nothing was anchored. Ask for it.
- **The fingerprint you were given does not match the one the tool reports.** The
  package was signed by a different station. Do not accept it, and do not accept a
  replacement fingerprint offered along with the package.
- **Any check skipped for a reason you could have been given the input for.** A
  certificate, a revocation list, the station's public key: ask, then run it again.
- **A revocation list with no date on it, or one older than the operator's own
  stated refresh.** A stale list and no list answer the same question the same way.
- **A FAIL anywhere.** The report names the byte and the field. Send that back
  rather than arguing about it: a format mismatch is a fact, not an opinion.
- **Check numbers in the report that are not the ones this document names** (C01 to
  C20). This document describes one version of the tool, and a report with different
  numbers is a different version. Do not upgrade on your own to make it fit and do
  not assume the difference is harmless: ask the issuer which version you are looking
  at and what changed, then decide. A check that quietly changed what it proves is
  the exact failure this whole arrangement exists to catch.

## 7. If you are the one sending a case

Send the `.qpkg`, the fingerprint by a different route, the certificate if the device
has one, and the current revocation list. Tell the recipient which version of the
tool you used: the report lists its checks by number, and a report with different
numbers is a different version.
