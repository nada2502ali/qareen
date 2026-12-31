#pragma once
/* Q437: the effect a caller is about to perform, in its own header so that a file which only needs to
 * name one - the five apps that take the radio, the HAL boundary - does not have to include the gate,
 * which pulls in the register and its claim table. Two headers in this tree define a type called
 * hb_claim_t, so including the gate where only the effect kind is needed breaks the app files. */
typedef enum hb_effect_e {
    HB_EFFECT_SCOPED_APP = 0, // run an app that acts on a named target
    HB_EFFECT_RADIO_TX,       // transmit on any radio
    HB_EFFECT_CARD_WRITE,     // write to a card
    /* No caller today, and the register says so rather than implying coverage. What the
     * one outside-writer path actually looks like, as of this commit:
     *
     * - hb_web.c:200 writes an uploaded file to <storage>/inbox from the file-transfer
     *   page. It sits behind hb_web.c's token_ok(), and that token is not per-session: it
     *   is per-device and permanent, generated once at init into NVS under ap_token, 16
     *   hex characters, regenerated only if shorter than eight (hb_netmgr.c:33-36), and it
     *   travels as a URL query parameter. One credential covers reads and writes alike -
     *   /, /status, /files, /get and /put all sit behind the same check.
     * - hb_web.c contains no gate and no scope check, so the page is reachable with the
     *   radio up and no scope installed.
     * - Turning transfer on IS a gated effect with a read-back proof (hb_netmgr's
     *   xfer-on/xfer-off, HB_EFFECT_CONSOLE_WRITE from the console). The switch is gated;
     *   the write it enables is not. That asymmetry is the finding.
     * - The reason receiving is open is real and is stated at hb_web.c:103-106: the inbox
     *   is how a signed scope token reaches the device, so receiving one cannot require a
     *   scope token first. What bounds the blast radius today is that nothing applies an
     *   inbox file by itself: the only install is a press in the Mission app
     *   (app_mission.c:54-66), and the same code installs a hand-copied
     *   <storage>/tokens/token.qrt with the radio off - so a non-network bootstrap path
     *   exists.
     * Whether the transfer write should also require a signed scope token with this bit is
     * an open decision for the user. A comment here must not settle it.
     *
     * The evidence chain and the store write the card too and are deliberately not behind
     * the scope gate: gating the audit trail would let a refused token stop the record of
     * the refusal, which is worse than the write. The transfer write does leave an
     * evidence record now (hb_web.c, source "web:inbox"), stating that its authority was
     * the management token and not a scope. */
    HB_EFFECT_IR_TX,          // emit infrared
    HB_EFFECT_ERASE,          // destroy stored evidence or configuration
    HB_EFFECT_DEAUTH,         // a class the register refuses
    HB_EFFECT_JAM,            // a class the register refuses
    HB_EFFECT_CRED_CAPTURE,   // a class the register refuses
    HB_EFFECT_FLOOD,          // a class the register refuses
    HB_EFFECT_GPIO_DRIVE,     // drive a pin on the header: an action on the world
    HB_EFFECT_CONSOLE_WRITE,  // a serial console command that changes the device
    HB_EFFECT_LOCK_SET,       // set or clear the device PIN, from the device itself
    /* Marking a network as known, or forgetting one. It changes what the device will alert on -
     * an operator who marks a rogue AP as known has silenced a detection - so it belongs in the
     * chain. No claim row governs it and no capability bit gates it: it is a local privacy
     * setting, and the record is what makes it readable afterwards. */
    HB_EFFECT_BASELINE_SET,
    /* Q437/Q447: passive radio use - listening, scanning, sensing. It is an effect because it is what an app
     * is about to do with a radio it is taking, and the gate is asked at acquisition so that an app added
     * later cannot get the radio without saying which. It names no target: there is nothing to compare
     * against a CIDR, so refusing a scan of a network outside the scope would need a target invented for
     * it, which is the record this tree refuses to write. Its authority is HB_AUTH_PASSIVE - nothing is
     * presented, because nothing is acted on - so the gate allows it on a device with no scope and writes
     * the decision. The gate decides that; the interface that takes the radio does not decide it for the
     * gate. */
    HB_EFFECT_RADIO_RX,
    /* A station associating with a network the operator named. Not radio transmit: a join is the device
     * acting as a client of a network that already exists, which is what inspection needs and what the
     * management page offers. It has its own row so the record can say which act it was. */
    HB_EFFECT_WIFI_JOIN,
    /* The management access point the file-transfer page rides on: the device offering a service on a
     * network it runs. Its own row and its own bit, because it is a door and doors are counted. */
    HB_EFFECT_WIFI_AP,
    /* Q888: a capture leaving the card. Its own row rather than CARD_WRITE, because a chain entry that says a write
     * happened when a capture left the card is a record reporting on something other than what it measured. The
     * authority is the management token, the same credential the transfer page presents for an upload; there is no
     * presence path, because nobody standing at the device is involved in a download from another machine. Until this
     * row existed, the page recorded every upload and no download: a token holder could take every capture on the
     * card and the chain said nothing. */
    HB_EFFECT_CARD_READ,
    /* Q889: the inventory of captures - every name on the card. Its own class, because knowing what exists is the
     * step before taking it: a listing that leaves no record lets a token holder learn what the device holds without
     * the chain saying the inventory was read. Its authority is the management token, like the read it precedes.
     * The other two listings are not in this class and the row says why: / is a fixed page of endpoint names and
     * /status is device state - board, versions, uptime, heap, claim counts - with no capture name and no count of
     * them anywhere in its body. */
    HB_EFFECT_CARD_LIST,
    /* A5: one connect to one host on the network this device joined. Its own class, because it acts on a host that
     * exists - unlike RADIO_RX, which names no target because listening acts on nothing - and because folding it into
     * WIFI_JOIN would make the record say "joined" about a probe. The target is the address the caller names, which
     * the app reads from the subnet the join produced rather than from anything typed. */
    HB_EFFECT_NET_PROBE,
    HB_EFFECT__COUNT
} hb_effect_t;
