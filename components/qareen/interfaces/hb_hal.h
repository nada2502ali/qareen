#pragma once
#include "hb_types.h"
#include "hb_effect_id.h"
#include "hb_board_profile.h"
#include "hb_ir.h"   /* the IR target and detector the HAL carries */
#include "hb_ble_adv.h"   /* A6: the advertisement fields a BLE scan hands on */

// Hardware Abstraction Layer. Application and UI code never touch a driver
// directly; every capability is behind these calls, and every call is allowed
// to answer "no such hardware" instead of inventing a device.

typedef enum { HB_BUS_NONE = 0, HB_BUS_I2C, HB_BUS_SPI, HB_BUS_UART, HB_BUS_USB, HB_BUS_INTERNAL } hb_bus_t;

// Queue item 2: the unit's own identity, from the whole factory MAC, twelve hex characters. It is the
// only identity the part gives us before provisioning, and it is what a record uses to say which device
// observed something. A MAC that is all zeros or all ones is a real value on some parts and on some
// clones; two such devices formatting it would produce the same id, so this refuses to fabricate one and
// returns "QR-UNASSIGNED" instead. A record that says the device does not know what it is beats a record
// that states a falsehood in the shape of a fact.
const char *hb_hal_unit_id(void);

typedef struct {
    char name[24];
    char profile[20];
    char device_id[20];
    bool known;      // false: unknown board, running the safe default profile
} hb_board_t;

typedef struct {
    char id[HB_ID_LEN];
    char label[28];
    char detail[40];
    hb_bus_t bus;
    uint8_t addr;
    bool present;
} hb_module_t;

typedef enum { HB_CAP_UNAVAILABLE = 0, HB_CAP_READY, HB_CAP_BUSY } hb_cap_t;
typedef enum {
    HB_RADIO_IDLE = 0,
    HB_RADIO_SCAN,
    /* A station or management AP that is up is not a scan: it holds the radio for
     * as long as the connection lasts, and the arbiter has to be able to say so
     * instead of reporting "busy: scan" for a link that has been up for an hour. */
    HB_RADIO_WIFI,
    HB_RADIO_MONITOR,
    HB_RADIO_NFC,
    HB_RADIO_SUBGHZ,
    HB_RADIO_IR,
    /* BLE was filed under HB_RADIO_SCAN by its only caller, so the layer could not say that the BLE lab
     * holds the radio: the strip named "scan" for both labs and the arbiter reported the same mode for a
     * Wi-Fi sweep and a BLE advertisement scan. A mode is what the radio is being used for, and these are
     * two uses. Appended, so no existing mode changes value. */
    HB_RADIO_BLE,
    HB_RADIO__COUNT
} hb_radio_mode_t;

// The name of a mode, in one place. Two apps each kept a three-entry table and
// indexed it with this six-value enum, so opening Monitor or typing "mode" in the
// terminal while the NFC, sub-GHz or IR radio was held read past the end of the
// array and printed whatever followed it (Q10). A switch cannot fall out of step
// with the enum: adding a mode without naming it is a compiler warning here.
static inline const char *hb_radio_mode_name(hb_radio_mode_t m)
{
    switch (m) {
    case HB_RADIO_IDLE:    return "idle";
    case HB_RADIO_WIFI:    return "wifi";
    case HB_RADIO_SCAN:    return "scan";
    case HB_RADIO_MONITOR: return "monitor";
    case HB_RADIO_NFC:     return "nfc";
    case HB_RADIO_SUBGHZ:  return "subghz";
    case HB_RADIO_IR:      return "ir";
    case HB_RADIO_BLE:     return "ble";
    case HB_RADIO__COUNT:  break;
    }
    return "?";
}

typedef struct {
    char ssid[33];
    int8_t rssi;
    uint8_t channel;
    uint8_t auth;
    uint8_t bssid[6];
} hb_wifi_ap_t;
/* A6: the advertisement is parsed in core (hb_ble_adv.h) rather than here, so the same bytes are read the same way
 * on a device and in a host test. The HAL carries the result beside the address and the signal it measured. */
typedef struct { hb_ble_adv_t adv; uint8_t addr[6]; int8_t rssi; uint8_t addr_type; } hb_ble_dev_t;

// --- lifecycle / board -------------------------------------------------------
void hb_hal_init(void);
const hb_board_t *hb_hal_board(void);
bool hb_hal_is_host(void);
/* True when the values this build reports are fixtures rather than a device's
 * own. The UI draws a SIM tag wherever such a value is shown, so simulated data
 * is never presented as a reading. On a real board this is false. */
bool hb_hal_simulated(void);
/* Q261: true only under the host harness, where a frame may be drawn without the fixture tag so the strip
 * can be seen as a device draws it. It suppresses the tag and nothing else - it never claims a fixture
 * reading is measured. */
bool hb_hal_strip_tag_hidden(void);
/* Q265 closed: pixels the harness takes away from the status strip's right cluster, so the shed order can be
 * reached at all - no board's bar is narrow enough to reach its last steps. Host builds only, and the
 * subtraction is compiled out of a device image rather than left as a call that returns 0: this device makes
 * records, and a branch a runtime value can walk into the status bar is not something it should carry. */
#ifdef HB_HOST_BUILD
int hb_hal_strip_reserve_px(void);
#endif
size_t hb_hal_modules(hb_module_t *out, size_t max);
hb_result_t hb_hal_rescan(void);

// --- wifi --------------------------------------------------------------------
hb_cap_t hb_hal_wifi_state(void);
// Initialise the Wi-Fi driver without using it: idempotent, and the one entry any
// other component calls before touching esp_wifi_* (Q16).
hb_result_t hb_hal_wifi_ready(void);

/* The three driver calls that are not mode changes but still belong to the interface
 * layer: the MAC the AP names itself after, and the two configuration writes that
 * change what the AP and the station do. They lived in hb_netmgr.c until Q111, which
 * meant the radio gate's "everything else asks the arbiter" was false while it was
 * green: set_config is the call that changes AP and STA parameters, which is the same
 * class of change the arbiter exists to serialise. */
hb_result_t hb_hal_wifi_mac(bool ap, uint8_t out[6]);
hb_result_t hb_hal_wifi_ap_config(const char *ssid, const char *pass, uint8_t channel,
                                  uint8_t max_conn);
/* Q422 closed: bssid is the access point to join, or NULL for whichever answers to the SSID. A non-NULL bssid is set in the
 * station config as a pinned BSSID, which is what makes "join the one I picked" true. */
hb_result_t hb_hal_wifi_sta_config(const char *ssid, const char *pass, const uint8_t bssid[6]);
/* One radio, one owner. A second requester gets HB_ERR_BUSY rather than a
 * half-working radio.
 *
 * Q407: the handle is a lease, not a name. `owner` is a label for the screen and the
 * log; no decision reads it, so a widget that types "defense" gets nothing. acquire
 * fills the lease, release takes nothing else, and a lease whose generation, slot or
 * tag do not match a live grant is refused and counted as a forgery attempt. A lease
 * is spent once released: a second copy of it is refused, which the name could never
 * do, because two copies of a string are the same string. */
typedef struct {
    uint32_t gen;    /* the arbiter's generation when this lease was granted */
    uint16_t slot;   /* which slot granted it */
    uint16_t tag;    /* a per-grant value, so a stale copy does not match */
} hb_lease_t;

#define HB_LEASE_NONE ((hb_lease_t){ 0u, 0u, 0u })

/* Q417/Q437: taking the radio is taking an action on the world, so the gate runs here, and the caller
 * says which effect it is about to perform and at what. An app added later cannot get the radio
 * without naming one, which is why the gate is at acquisition rather than in each app: the app-level
 * version is the shape that left five transmitting sites ungated for a year. A network-bearing effect
 * must name a target inside the scope, and a passive one (RADIO_RX) names none. */
hb_result_t hb_hal_radio_acquire(const char *owner, hb_radio_mode_t mode, hb_effect_t effect,
                                 uint32_t target_ip_be, hb_lease_t *out);
hb_result_t hb_hal_radio_release(const hb_lease_t *lease);
/* The 18 Dec audit, items 1-4. Three calls, one rule each, and the rule is that the arbiter's own bookkeeping
 * must always be able to reach zero again without a reboot.
 *
 * hb_hal_radio_give_back() is the one way an app returns a radio it took. It answers what the arbiter answered,
 * and it leaves *held true when the arbiter would not take the lease back - a release that failed was discarded
 * at every call site and the app went on believing it had let go of a radio the arbiter still had.
 *
 * hb_hal_radio_release_owner() is a holder's own act: every lease that owner holds goes back, not whichever slot
 * happens to be first. A join made while the access point is up nests a second lease, and a stop that spent one
 * of two left the other with no caller left to release it.
 *
 * hb_hal_radio_reclaim() is the way back for a lease whose worker is gone. It is not a release by the holder -
 * the holder does not exist - so it is counted apart from both a release and a forgery, and it logs the reason
 * it was given. */
hb_result_t hb_hal_radio_give_back(hb_lease_t *lease, bool *held, const char *who);
uint32_t hb_hal_radio_release_owner(const char *owner);
uint32_t hb_hal_radio_reclaim(const char *owner, const char *why);

/* The kill switch outranks every lease: it bumps the generation, so every lease held
 * anywhere in the tree is stale at once, drops the radio and the capture to idle and
 * refuses acquires until hb_hal_radio_rearm(). It is not a transmit feature and does
 * not need one - it is what a stuck holder is cleared with, and what a detector uses
 * to stop counting. The reason is kept for the screen and the log. */
void hb_hal_radio_kill(const char *reason);
void hb_hal_radio_rearm(void);
bool hb_hal_radio_killed(void);
const char *hb_hal_radio_kill_reason(void);
/* Lease and forgery counters: a release that was refused because the caller did not
 * hold the lease is a different fact from a second feature asking for a busy radio,
 * and the two are counted apart so the page can say which happened. */
uint32_t hb_hal_radio_forgeries(void);
uint32_t hb_hal_capture_forgeries(void);

/* Blind windows: the intervals in which a receive-only holder was not holding the
 * radio, and so was not seeing what it was put there to see. A gap that is not written
 * down reads as a quiet network on somebody's screen, which is the lie this exists to
 * stop. An interval still open at boot is closed by the boot path at boot time with its
 * duration marked unknown, because the device was not running to see the end. */
#define HB_BLIND_MAX 8
typedef struct {
    uint32_t start_ms;
    uint32_t end_ms;      /* 0 while the window is open */
    bool unknown_end;     /* closed at boot: the end is not a measurement */
    char holder[16];
    hb_radio_mode_t mode;
    char reason[24];
} hb_blind_window_t;

uint32_t hb_hal_radio_blind_count(void);
bool hb_hal_radio_blind_get(uint32_t i, hb_blind_window_t *out);
/* Called once at boot, before any feature runs: closes a window the device died inside. */
void hb_hal_radio_blind_boot_close(uint32_t now_ms);

/* Frame capture is one resource on this chip: the driver has a single promiscuous
 * bit, so CSI and the passive monitor cannot both be on. Two features sharing it by
 * luck is not sharing: whichever stopped first cleared the bit for the other, whose
 * screen still said it was watching (Q86). Same rules as the radio arbiter - one
 * owner, refusals counted and logged with both names. */
hb_result_t hb_hal_capture_acquire(const char *owner, hb_lease_t *out);
hb_result_t hb_hal_capture_release(const hb_lease_t *lease);
/* Whether a capture lease is still the one the arbiter is honouring. A kill
 * bumps the generation, so a holder that kept the old lease must not treat
 * itself as the capture owner after a rearm. */
bool hb_hal_capture_lease_live(const hb_lease_t *lease);
const char *hb_hal_capture_owner(void);
uint32_t hb_hal_capture_refusals(void);
hb_radio_mode_t hb_hal_radio_mode(void);
const char *hb_hal_radio_owner(void);
/* Q777: why the last acquire was refused, in the gate's own words, so a page can say what happened instead of inventing
 * a reason. NULL when nothing has been refused since boot. */
const char *hb_hal_radio_refusal(void);
/* The decision behind the last refusal, as the gate's own enum, so a surface can say it short from the gate's table
 * (hb_gate_decision_short) instead of keeping a second table of its own. 0 is HB_GATE_ALLOW: nothing refused. Typed as
 * int because this interface header is below the gate and does not include it; the implementation in hb_radio.c
 * returns the enum, and every caller passes it straight to the gate's two name functions. */
int hb_hal_radio_refusal_decision(void);
/* Refusals since boot: a shared bus that answers "not found" is usually this. */
uint32_t hb_hal_radio_refusals(void);

/* The Wi-Fi mode, start and stop go through the arbiter, and only interfaces/
 * may call esp_wifi_set_mode, esp_wifi_start or esp_wifi_stop; `make radio`
 * fails the build for anything else (N2). */
/* Pin ownership. The board claims every pin its profile uses at bring-up; the
 * HAL refuses to configure a claimed pin, and the GPIO app offers only the free
 * ones. Nothing outside interfaces/ may touch a pin directly, and `make pin`
 * fails the build for anything that tries (N1). */
void hb_hal_pin_reset(void);
hb_result_t hb_hal_pin_claim(int pin, const char *owner);
bool hb_hal_pin_claimed(int pin);
const char *hb_hal_pin_owner(int pin);       // NULL when the pin is free
int hb_hal_pin_free(int *out, int max);      // total free, writes up to max
int hb_hal_pin_claimed_list(int *pins, const char **owners, int max);
hb_result_t hb_hal_pin_release(int pin, const char *owner);   // holder only

/* Roles, not numbers: the app asks for a role and the board answers the pin or
 * -1. HB_ERR_NO_HW means this board has no such pin. */
hb_result_t hb_hal_pin_claim_role(hb_pin_role_t role, const char *owner, int *pin);
hb_result_t hb_hal_pin_release_role(hb_pin_role_t role, const char *owner);
bool hb_hal_pin_role_exists(hb_pin_role_t role);

/* The mode call takes a lease and hands it back, because the code that took it is the only code that knows when
 * the work it took it for is over. It used to throw the handle away, so nothing could give the lease back and a
 * successful join held the radio for the rest of the boot. */
/* The effect is the caller's to name: a mode change is not one act. A station joining a network the
 * operator chose and the device running its own access point are different acts with different rows,
 * and borrowing RADIO_TX for both recorded them as a transmission. */
hb_result_t hb_hal_radio_wifi_mode(const char *owner, hb_effect_t effect, int wifi_mode, hb_lease_t *out);
hb_result_t hb_hal_radio_wifi_start(const hb_lease_t *lease);
hb_result_t hb_hal_radio_wifi_stop(const hb_lease_t *lease);
hb_result_t hb_hal_wifi_scan(uint32_t timeout_ms, size_t *count);
size_t hb_hal_wifi_results(hb_wifi_ap_t *out, size_t max);
/* A7: how many access points the last completed scan found, before any cap or filter. hb_hal_wifi_results answers how
 * many it could hand over, which is the smaller number when the table holds more than the caller asked for - and the
 * page printed that as "found", so a scan of 30 networks over a 24-row table said 24 found. */
size_t hb_hal_wifi_found(void);
// Passive monitoring: frames go to the callback, nothing is transmitted. The callback carries the frame's own
// channel, read from the radio's per-frame metadata: a monitor that hops cannot tell which dwell a frame arrived
// on from its own state, because the receiver has moved on by the time the callback runs.
hb_result_t hb_hal_wifi_promiscuous(const char *owner, bool on,
                                   void (*cb)(const uint8_t *frame, int len, int8_t rssi, uint8_t channel));
/* Channel hopping for the passive monitor: only the capture holder may move the receiver, and only while it holds
 * capture, and only to a channel the current region allows. The note on the defense page described a sweep that
 * nothing performed until this call existed (QAR-H07). Receive-only: setting the channel transmits nothing. */
hb_result_t hb_hal_wifi_set_channel(const char *owner, uint8_t channel);
uint8_t hb_hal_wifi_channel(void);   /* 0 until a holder sets one */

// --- net ---------------------------------------------------------------------
/* A5: one probe of one host on the network this device joined. The answer is the measurement rather than a bool: a
 * connect the host refused, a connect that timed out and a port that answers are three different sentences on the
 * page, and a bool would collapse the first two into "no" - which is the state this page exists to keep apart.
 *
 * The gate is asked inside this call, with the target as an address, so an app added later cannot probe a host
 * without naming it. There is no call here that probes a network the device has not joined: the caller has no address
 * to pass, and a probe with no target is refused by the gate rather than guessed at. */
typedef enum {
    HB_NET_REFUSED = 0,     /* the host answered and refused the connect */
    HB_NET_TIMEOUT,         /* nothing answered inside the window the caller named */
    HB_NET_OPEN,            /* the port accepted a connection */
    HB_NET_GATE_REFUSED,    /* the gate refused: no scope covers the target, or no target at all */
    HB_NET_RATE_LIMITED,    /* the caller is probing faster than the stated rate */
} hb_net_answer_t;
const char *hb_net_answer_name(hb_net_answer_t a);
/* The rate, in milliseconds between probes, is a number in the code and on the page: a device that quietly walks a /24
 * every few seconds is doing something the person holding it did not ask for. */
#define HB_NET_PROBE_MIN_GAP_MS 40u
hb_net_answer_t hb_hal_net_probe(const char *ip, uint16_t port, uint32_t timeout_ms);
/* Why the last probe was refused by the gate, in the gate's own words. A page that says "the gate refused" without
 * saying which decision is a page that sends its reader to the wrong screen: no scope, an image the manifest disowns
 * and a target the token does not cover are three different repairs. */
const char *hb_hal_net_last_refusal(void);

// --- ble ---------------------------------------------------------------------
bool hb_hal_ble_present(void);
hb_result_t hb_hal_ble_scan(uint32_t ms, size_t *count);
size_t hb_hal_ble_results(hb_ble_dev_t *out, size_t max);
/* A9: every advertisement report as it arrives, for a window of `ms`. The table above keeps one row per address, overwrites
 * that row on the next sighting and stops at the HAL's own cap, so a page that reads the table cannot count a flood: the
 * rate is exactly the thing the table throws away. This hands the page the reports themselves, and returns in
 * `scanned_ms` how long the radio was actually scanning, which is the fact a page must show when the radio is shared and
 * a smaller flood and a lower duty look the same. Receive-only, like the scan it wraps. */
hb_result_t hb_hal_ble_watch(void (*cb)(const uint8_t *data, uint8_t len, int8_t rssi, const uint8_t addr[6]),
                             uint32_t ms, uint32_t *scanned_ms);

// --- gpio --------------------------------------------------------------------
hb_result_t hb_hal_gpio_config(int pin, bool output);
hb_result_t hb_hal_gpio_write(int pin, int level);
hb_result_t hb_hal_gpio_read(int pin, int *level);

// --- input -------------------------------------------------------------------
// One control surface per board: an encoder with a push switch, a trackball, a
// keyboard, or nothing at all. The UI consumes events, never GPIO numbers, so a
// board that has no input says so instead of pretending a key was pressed.
typedef enum {
    HB_KEY_NONE = 0, HB_KEY_PREV, HB_KEY_NEXT, HB_KEY_PRESS, HB_KEY_BACK,
    HB_KEY_CHAR,   // a printable character, in `ch`
    /* The two arrows are keys of their own on a keyboard board, and they are the only keys LVGL's keypad
     * path forwards to the focused object as a key event (NEXT and PREV are consumed for focus movement
     * first, lv_indev.c:766-779). Appended rather than inserted so no existing key's number moves. */
    HB_KEY_LEFT, HB_KEY_RIGHT,
} hb_key_t;

typedef struct {
    int8_t ticks;        /* detents since the last poll, negative = backwards */
    bool pressed;        /* the switch is down now */
    bool pressed_edge;   /* it went down since the last poll */
    bool released_edge;  /* it came up since the last poll */
    hb_key_t key;        /* a discrete key, on boards that have keys */
    char ch;             /* the character, when key == HB_KEY_CHAR */
    bool shift;          /* a shift key is down: the next character is upper case */
    /* The board's own user key, under the vendor's name. On the LilyGo T-Embed CC1101 the
     * vendor's README defines BOARD_USER_KEY 6 beside BOARD_PWR_EN 15 and lists the encoder
     * as INA 4 / INB 5 / KEY 0, its pin map calls it an independent key on GPIO6 sourced to
     * schematic page 2, and the schematic shows IO6 to SW3. It is read and reported here and
     * given no action: what the key does is the sheet's decision, and a binding invented in
     * the HAL would be a second owner of it. */
    bool user_key;       /* the user key is down now (active low, pull-up on) */
    bool user_key_edge;  /* it went down since the last poll */
} hb_input_state_t;

bool hb_hal_input_present(void);
void hb_hal_input_init(void);
void hb_hal_input_poll(hb_input_state_t *out);
/* The user key's state without consuming a poll: the frame record asks this so that reading
 * the record cannot move the input the probe is driving. */
bool hb_hal_user_key_down(void);

/* Frames this radio handed us and frames our own callback dropped because the
 * consumer was busy. Radio-level loss cannot be measured from inside the driver
 * and is never reported as if it were. */
void hb_hal_wifi_capture_stats(uint32_t *frames, uint32_t *drops);

/* Channel state information, receive only: the radio reports the amplitude and
 * phase of what it heard. The callback runs in the Wi-Fi task, so it must not
 * allocate, log or wait. */
hb_result_t hb_hal_wifi_csi(const char *owner, bool on, void (*cb)(const int8_t *buf, uint16_t len, int8_t rssi));
uint32_t hb_hal_wifi_csi_count(void);

// --- ir ----------------------------------------------------------------------
bool hb_hal_ir_present(void);
hb_result_t hb_hal_ir_send_nec(uint16_t addr, uint8_t cmd);
/* The named-target form is internal to the HAL now: hb_hal_ir_send_nec() builds the descriptor and calls it, and no
 * caller outside the file needs a descriptor of its own. Q464 is the row that gives the transmit an app, and the receive
 * side that used to sit here came out with nothing at all behind it, not even a suite. */

// --- nfc ---------------------------------------------------------------------
bool hb_hal_nfc_present(void);
hb_result_t hb_hal_nfc_poll(char *uid_hex, size_t n);

// --- sub-ghz -----------------------------------------------------------------
bool hb_hal_subghz_present(void);
hb_result_t hb_hal_subghz_status(char *out, size_t n);

// --- sensors -----------------------------------------------------------------
size_t hb_hal_sensor_count(void);
const char *hb_hal_sensor_chip(size_t idx);
bool hb_hal_sensor_has_driver(size_t idx);
hb_result_t hb_hal_sensor_read(size_t idx, char *label, size_t ln, float *value,
                               char *unit, size_t un);

// --- storage -----------------------------------------------------------------
/* What happened to the evidence volume. A mount failure used to be answered by
 * formatting the FAT volume, and the format was invisible: the same "mounted at
 * /storage" line as a healthy boot, so a person found out when the Logs app was
 * empty and a case id no longer resolved. Only a blank volume may be formatted now;
 * a damaged one is refused and named (Q88). */
typedef enum {
    HB_STORAGE_ABSENT = 0,   /* not mounted yet, or no partition */
    HB_STORAGE_MOUNTED,      /* mounted, contents kept */
    HB_STORAGE_FORMATTED,    /* was blank, formatted, nothing to lose */
    HB_STORAGE_DAMAGED,      /* refused: a damaged volume is not erased */
} hb_storage_state_t;

hb_storage_state_t hb_hal_storage_state(void);
const char *hb_storage_state_name(hb_storage_state_t st);

/* The decision itself, pure, so the host can check it: a volume is formatted only
 * when it is blank. Nothing else may destroy an evidence trail. */
static inline bool hb_storage_may_format(bool blank) { return blank; }

hb_result_t hb_hal_storage_mount(void);
bool hb_hal_storage_mounted(void);
hb_result_t hb_hal_storage_usage(uint32_t *used_kb, uint32_t *total_kb);

// External RAM as the running chip actually sees it, not as the profile hoped.
// Absent PSRAM is a degraded device, not a dead one (register H13).
bool hb_hal_board_psram_present(void);
uint32_t hb_hal_board_psram_total_kb(void);
const char *hb_hal_storage_root(void);

// The 8.3 name the volume keeps beside a long one, or false when it has none (exFAT keeps no short names, the
// host has no such volume, and a volume that is not mounted answers false). The alias is what the driver
// generated, so for a name its codepage cannot represent it is a row of underscores: it identifies an entry,
// it does not label one, and nothing may show it as if it were the name.
bool hb_hal_storage_alias(const char *dir, const char *name, char *out, size_t n);

// --- power -------------------------------------------------------------------
hb_result_t hb_hal_power_battery(int *pct, bool *charging);
hb_result_t hb_hal_power_temp(float *c);
