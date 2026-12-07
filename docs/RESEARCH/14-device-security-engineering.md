# 14 - Security engineering for the device itself

File 09 covers the code: build gates, memory rules, parsers, fuzzing. This file covers the things that are not in the C: how the authorisation model is enforced so that the terminal and a plugin cannot walk around it, how the audit record is made tamper-evident, what a factory reset must and must not destroy, and what happens when the person holding the device is not its owner.

**Platform facts used here.** Raspberry Pi 5 as the host with secure boot available through OTP fuses ([Raspberry Pi secure boot documentation](https://github.com/raspberrypi/usbboot/blob/master/docs/secure-boot.md)); ESP32-S3 with Secure Boot v2 RSA-3072 and DS-backed device identity (file 10); Linux capabilities and systemd sandboxing on the host.

---

## 14.1 The authorisation model, as code

The rule the product needs: **receiving needs no permission; transmitting needs a permission that names the target, the parameters and the window, and the check happens in the process that holds the radio, not in the UI.**

### The three pieces

**1. A signed authorisation token.** A statement, signed by the owner's key, with these fields:

| Field | Example | Why |
| --- | --- | --- |
| `operator` | person or account that will run the test | Accountability |
| `asset_owner` | the party that authorised it | The legal basis (file 11) |
| `scope.ssids` / `scope.bssids` | named networks or a named BSSID list | Limits what can be targeted |
| `scope.frequencies` | for example 2402-2480 MHz, 433.05-434.79 MHz | Limits the radio |
| `scope.frame_classes` | beacon, probe response, action, replay | Limits the act, not just the target |
| `window` | start and end, with timezone | Limits when |
| `contact` | who can stop it, and how | The stop condition |
| `not_after` | hard expiry | Prevents reuse next month |

Signature: Ed25519 through libsodium on the Pi. File 10 established that EdDSA is not exposed by IDF's Mbed TLS on the S3, so the token is verified on the Pi and the broker passes only a validated, short-lived grant to the radio layer. That keeps the crypto where it exists and the radio where it lives.

**2. A privileged broker.** One small daemon owns the radio devices. It holds `CAP_NET_RAW` and `CAP_NET_ADMIN` and nothing else, and it is the only process that can call the transmit path. The UI, the terminal and plugins talk to it over a Unix socket and are identified by `SO_PEERCRED`, so a plugin cannot pretend to be the UI.

**3. Enforcement at the radio parameter level.** The broker checks the grant against the actual call: this frame class, this channel or frequency, this time, this target. A checkbox in the UI is not a check. The check is a comparison of the outgoing parameters against the signed scope, and a mismatch is a refusal with a reason shown to the user.

### Why the terminal and a plugin cannot bypass it

- The terminal runs as an unprivileged user with `NoNewPrivileges=yes`, so `sudo` inside it fails.
- The radio device nodes are owned by a group only the broker is in, with udev rules that set the permissions at device creation.
- The unprivileged services run under a systemd unit with `CapabilityBoundingSet=` limited to what they need (usually nothing), `SystemCallFilter=` to a whitelist, `ProtectSystem=strict`, `PrivateNetwork=` where the service does not need the network, and `RestrictAddressFamilies=` for the families it does ([systemd.exec](https://www.freedesktop.org/software/systemd/man/latest/systemd.exec.html)). The capability model itself is documented in [capabilities(7)](https://man7.org/linux/man-pages/man7/capabilities.7.html).
- A plugin is a separate process with the same restrictions, and the only path to a transmit is the socket, where the same grant check applies.

The failure mode to design against is the one every device in this class has: an "advanced mode" that runs the UI as root because it was easier. That single decision deletes this entire section.

### What the broker must log, always

Every transmit, refused or allowed: the grant id, the parameters, the decision, the timestamp, and the process identity. Every receive session start and stop, with the monitoring plan. Logging is not optional and cannot be disabled by a plugin.

---

## 14.2 The audit record

The record has to answer: what did this device do, when, under whose authority, and has anything been changed since.

### The chain

Each record contains the hash of the previous record, a monotonic sequence number, the boot id, and the payload. The chain head is what gets anchored. This detects deletion, insertion and reordering, not just modification.

### Forward integrity

A hash chain alone fails the obvious attack: someone with root rewrites the whole chain from the point they compromised it. Schneier and Kelsey's construction addresses this with MAC chaining plus key evolution, so old records cannot be recomputed without keys that no longer exist on the device ([Secure Audit Logs to Support Computer Forensics](https://www.schneier.com/academic/archives/1999/05/secure_audit_logs_to.html), ACM TISSEC 1999). For our scale, a simpler version is enough: a per-boot key derived from a hardware root, records MACed with a key that is ratcheted forward after each write, and the ratchet state in RAM only. A reboot loses the ability to extend the chain, which is visible, and an attacker who reboots cannot rewrite the past.

### Anchoring

The chain head is written somewhere the device does not control: the customer's log collector, a second device, or an RFC 3161 timestamp from a TSA at export. Without an anchor the chain proves only that the current holder has not been careless.

### What the record cannot do

- It cannot prove the device was not compromised before the anchor.
- It cannot prove a frame was received from a particular device, only that bytes with those fields were on the air.
- It cannot survive a factory reset, which is why the reset is itself a recorded event (14.3).

---

## 14.3 Factory reset and the data lifecycle

A reset that leaves keys behind is not a reset. A reset that destroys evidence the owner needs is a data loss incident. Both have to be specified, not left to whoever writes the menu item.

| Data | On reset | Why |
| --- | --- | --- |
| Device identity key and any provisioned credentials | Destroy | The next owner must not inherit an identity (file 06) |
| Authorisation grants and their private keys | Destroy | A stale grant is a standing permission |
| Evidence captures and audit records | Destroy only after the user confirms an export, or after an explicit "destroy without export" that is recorded before destruction | Otherwise the reset is a way to lose a case |
| Settings, Wi-Fi profiles, paired devices | Destroy | They identify the previous owner |
| Calibration constants and radio profiles | Re-derive or keep per policy | They are not personal data, but a stale calibration is a silent accuracy bug |
| Firmware and secure boot state | Keep | Reset is not a downgrade path |

**Mechanism.** On eMMC and SD, overwriting is not a reliable erase: wear levelling keeps old copies. The defensible approach is cryptographic erase, destroying the key that makes the data readable, which is one of the sanitization methods NIST SP 800-88 Revision 1 describes ([SP 800-88r1](https://csrc.nist.gov/pubs/sp/800/88/r1/final)). The requirement that follows for the storage design: user data must be encrypted at rest under a key that can be destroyed, or the reset claim is false.

**Provability.** A reset writes a final record to the chain (reset requested, by whom, what was destroyed), anchors the head if a network is available, and only then destroys the keys. The next boot shows a reset record that a third party can check against the anchor.

---

## 14.4 When the person holding it is not the owner

Three cases, with different answers.

**Theft or loss.** The attacker gets the hardware and whatever the storage protects. If user data is encrypted at rest under a key derived from a passphrase the attacker does not have, the loss is the hardware. If the key is stored on the device, the loss is the evidence and the identity. This is the single design decision that determines which of those sentences is true, and it has to be made before the first field unit ships.

**Coercion.** A duress mode can present a clean device while the real data stays hidden. It is worth having only if it is honest: it must be documented as protecting against a casual attacker, it must not be presented as protection against someone who can image the storage, and it must not silently destroy evidence in a way that surprises the owner later. `[inferred]` My recommendation is a duress passphrase that unlocks a decoy profile, plus a documented warning, rather than an automatic wipe on wrong attempts, which is a data loss feature with a security-sounding name.

**Rogue firmware.** Two chains have to hold.

- **Host.** Raspberry Pi 5 secure boot, once the OTP fuses are programmed, cannot be disabled and a different key cannot be programmed. On Pi 5 the boot ROM requires `bootsys` to be signed by Raspberry Pi's key and counter-signed with the customer key, checks the customer public key against the hash in OTP, and verifies the kernel and dependencies against a signature made with the customer's RSA key ([Raspberry Pi secure boot](https://github.com/raspberrypi/usbboot/blob/master/docs/secure-boot.md)).
- **Radio co-processor.** ESP32-S3 Secure Boot v2 with RSA-PSS 3072, flash encryption and anti-rollback (file 10). The S3 chain is what stops a swapped co-processor firmware from being the thing that transmits.

What this does not cover: a modified filesystem on an already-signed host, unless the kernel verifies the rootfs too. If the threat model includes an attacker with the device and time, the honest statement is that physical access plus an unverified rootfs equals control of the device, and the only mitigations are encryption at rest and an anchored audit record that shows the gap.

---

## 14.5 Tests this section implies

1. **Grant enforcement.** Attempt a transmit from the terminal and from a plugin with no grant, with an out-of-scope channel, with an expired grant, and with a valid grant. Four refusals with four distinct messages, and four audit records.
2. **Socket identity.** Run a plugin that opens the broker socket and claims to be the UI. It must be refused on peer credentials, not on a string.
3. **Chain tamper.** Delete a record, modify a record, reorder two records, and replay an old chain head. Each must be detectable at the next verification.
4. **Anchor failure.** Export with no network. The package must say the anchor is absent, not present a device-time record as externally timestamped.
5. **Reset.** Confirm that identity keys, grants and settings are unrecoverable after reset, that an unexported capture is not silently destroyed, and that the reset record survives the reset.
6. **Boot chain.** Flash an unsigned host image and an unsigned co-processor image on a provisioned unit. Both must fail closed.
