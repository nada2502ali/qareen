#pragma once
#include "hb_types.h"
#include "hb_board_profile.h"
#include "hb_ir.h"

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
typedef struct { char name[24]; uint8_t addr[6]; int8_t rssi; uint8_t addr_type; } hb_ble_dev_t;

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
/* Q265: pixels the harness takes away from the status strip's right cluster, so the shed order can be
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
hb_result_t hb_hal_wifi_sta_config(const char *ssid, const char *pass);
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

hb_result_t hb_hal_radio_acquire(const char *owner, hb_radio_mode_t mode, hb_lease_t *out);
hb_result_t hb_hal_radio_release(const hb_lease_t *lease);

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
bool hb_hal_capture_lease_live(const hb_lease_t *lease);
const char *hb_hal_capture_owner(void);
uint32_t hb_hal_capture_refusals(void);
hb_radio_mode_t hb_hal_radio_mode(void);
const char *hb_hal_radio_owner(void);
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

hb_result_t hb_hal_radio_wifi_mode(const char *owner, int wifi_mode);
hb_result_t hb_hal_radio_wifi_start(const char *owner);
hb_result_t hb_hal_radio_wifi_stop(const char *owner);
hb_result_t hb_hal_wifi_scan(uint32_t timeout_ms, size_t *count);
size_t hb_hal_wifi_results(hb_wifi_ap_t *out, size_t max);
// Passive monitoring: frames go to the callback, nothing is transmitted.
hb_result_t hb_hal_wifi_promiscuous(const char *owner, bool on, void (*cb)(const uint8_t *frame, int len, int8_t rssi, uint8_t channel));
/* Channel hopping for the passive monitor: only the capture holder may move
 * the receiver, and only while it holds capture. The defense note has always
 * described a 13-channel sweep; this is the call that makes the sweep real
 * instead of a sentence about one (QAR-H07). Receive-only: setting the
 * channel transmits nothing. */
hb_result_t hb_hal_wifi_set_channel(const char *owner, uint8_t channel);
uint8_t hb_hal_wifi_channel(void);   /* 0 until a holder sets one */

// --- ble ---------------------------------------------------------------------
bool hb_hal_ble_present(void);
hb_result_t hb_hal_ble_scan(uint32_t ms, size_t *count);
size_t hb_hal_ble_results(hb_ble_dev_t *out, size_t max);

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
} hb_key_t;

typedef struct {
    int8_t ticks;        /* detents since the last poll, negative = backwards */
    bool pressed;        /* the switch is down now */
    bool pressed_edge;   /* it went down since the last poll */
    bool released_edge;  /* it came up since the last poll */
    hb_key_t key;        /* a discrete key, on boards that have keys */
    char ch;             /* the character, when key == HB_KEY_CHAR */
    bool shift;          /* a shift key is down: the next character is upper case */
} hb_input_state_t;

bool hb_hal_input_present(void);
void hb_hal_input_init(void);
void hb_hal_input_poll(hb_input_state_t *out);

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
/* The gated IR transmit boundary. The target is a descriptor (NEC address +
 * command + capped repeats), never a raw waveform. The module declaration
 * (permissions, scope, target kind, recorded effect) and the target are
 * validated, the kill switch and radio lease are honored, and the gate
 * writes its authorisation record before anything could emit. Until a
 * board IR front end is confirmed, the outcome is HB_ERR_NO_HW recorded
 * with the target descriptor as proof value: nothing is emitted and the
 * record does not pretend otherwise. Claim C15 stays STUB. */
hb_result_t hb_hal_ir_send_nec_target(const hb_ir_target_t *target);
hb_result_t hb_hal_ir_send_nec(uint16_t addr, uint8_t cmd);
/* Detector mirror, shipped with the transmit module: decode received NEC
 * durations and keep counts plus the last decoded target. Receive-only;
 * no scope is asked for because it acts on nothing. */
hb_result_t hb_hal_ir_detect_nec(const uint32_t *durations_us, size_t n,
                                 hb_ir_target_t *out);
void hb_hal_ir_detector_snapshot(hb_ir_detector_t *out);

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

// --- power -------------------------------------------------------------------
hb_result_t hb_hal_power_battery(int *pct, bool *charging);
hb_result_t hb_hal_power_temp(float *c);
