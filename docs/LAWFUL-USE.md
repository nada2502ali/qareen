# Lawful use

Qareen is a handheld for looking at the radio spectrum around you and for
testing networks you are allowed to test. That is the whole of it.

## What it is for

- Seeing what is broadcasting nearby: which networks, on which channels, how
  strong, and whether the traffic looks like an attack in progress.
- Defensive monitoring. The radio listens. It does not transmit unless a
  person asks it to.
- Testing a network you own or have written permission to test: your own lab,
  your own router, a client's network under a signed scope.
- Learning how 802.11, BLE, sub-GHz and NFC actually behave, on hardware you
  hold in your hand.

## What it is not

- It is not a way to get onto a network that is not yours. It does not capture
  passwords, does not run a fake login page, and does not pretend to be a
  person, a company or a network you did not set up.
- It is not a jamming device. Nothing in it blocks, deafens or overpowers
  another radio.
- It is not an excuse. Owning a tool that can transmit is not permission to
  transmit at somebody else's network.

## What the firmware refuses

Nine of the thirty rows in the claim register are refusals rather than gaps.
Eight of them are the capabilities that would make this a weapon instead of a
tool, and the ninth is a time anchor this firmware does not have:

- **Jamming.** Nothing in the tree blocks, deafens or overpowers another radio.
- **Deauthentication.** No frame is sent to knock a client off a network.
- **Credential capture.** No fake login page, no password capture, and nothing
  that pretends to be a person, a company or a network you did not set up.
- **Flooding.** No beacon, probe or authentication flood, and no message spam.
  Airtime is shared with devices that never agreed to be part of a test.
- **Sub-GHz transmit, NFC write and IR transmit.** None of them has a path in
  this build: the sub-GHz app says so on its own screen, the NFC write is absent
  and the IR transmit row is drawn disabled.

Wi-Fi is the one radio here that transmits, and only when a person starts it: it
can join a network you name, or run its own access point, and it transmits on
either. BLE listens. Nothing in this firmware transmits until a person asks for
it, and the app that can says which mode it is in.

None of them is behind a setting, a licence key or a permission, and no scope
unlocks one. The gate returns a refusal before it looks at a scope, a token or
a grant, and the path that would do the work is either absent from the tree or
returns without sending. Each refused row and its reason is in
`docs/CLAIMS.md`.

## Your responsibility as the operator

You are responsible for where you point it and what you do with it. In most
countries, including Egypt, interfering with a network you do not own or have
written permission to test is a criminal offence, and so is using a device to
commit one. Keep the written permission. Name the network, the window and the
person who authorised it in the case file before an active test, not after.
Defensive listening needs no permission in most places, but it is still your
call to know your local rules.

If you are not sure whether you may test something, do not test it.

## Licensing and sale

Qareen is open source. The source is public, the schematics are public, and
nothing here is sold. There is no vendor to blame and no licence key to lose.
If you build one and hand it to somebody, this page goes with it.

## Not legal advice

This page is a plain statement of intent, not legal advice, and it is not a
substitute for a lawyer in your jurisdiction. The legal background this project
worked from, with its own limits stated, is in `docs/RESEARCH/18-egypt-authorisation-and-licensing.md`.
