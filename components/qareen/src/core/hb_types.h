// Qareen core types. No hardware dependencies.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define HB_MAX_APPS      24
#define HB_MAX_SUBS      16
#define HB_LOG_RING      160
#define HB_NAME_LEN      24
#define HB_ID_LEN        16
#define HB_TAG_LEN       12
#define HB_MSG_LEN       96

typedef struct lv_obj_t lv_obj_t;   // same typedef LVGL uses, so both can be included

typedef enum {
    HB_OK = 0,
    HB_ERR = -1,
    HB_ERR_PERM = -2,
    HB_ERR_STATE = -3,
    HB_ERR_NOMEM = -4,
    HB_ERR_NO_HW = -5,
    HB_ERR_SCOPE = -6,
    HB_ERR_BUSY = -7,
    HB_ERR_ARG = -8,
    /* The action was allowed and its authorisation record could not be written. Its own code
     * because HB_ERR_PERM sent the operator to the permissions screen for a card that could
     * not take the record - the gate already distinguished the two, and the collapse happened
     * on the way to the UI (Q193). */
    HB_ERR_UNRECORDED = -9,
} hb_result_t;

typedef enum { HB_LOG_DEBUG = 0, HB_LOG_INFO, HB_LOG_WARN, HB_LOG_ERROR } hb_log_level_t;

typedef enum { HB_APP_STOPPED = 0, HB_APP_RUNNING, HB_APP_BACKGROUND, HB_APP_FAILED } hb_app_state_t;

typedef enum { HB_CAT_SYSTEM = 0, HB_CAT_OFFENSIVE, HB_CAT_DEFENSIVE, HB_CAT_LAB, HB_CAT_HARDENING } hb_app_cat_t;

// Permission bits. Declared by every application manifest, granted by the operator.
#define HB_PERM_STORAGE_R  (1u << 0)
#define HB_PERM_STORAGE_W  (1u << 1)
#define HB_PERM_NET_READ   (1u << 2)
#define HB_PERM_NET_CONFIG (1u << 3)
#define HB_PERM_HW_RF      (1u << 4)
#define HB_PERM_HW_GPIO    (1u << 5)
#define HB_PERM_HW_IR      (1u << 6)
#define HB_PERM_HW_NFC     (1u << 7)
#define HB_PERM_SYS_ADMIN  (1u << 8)
#define HB_PERM_RF_TX      (1u << 9)   // transmitting is separate from reading
#define HB_PERM_ALL        0xFFFFFFFFu

typedef enum {
    HB_EV_NONE = 0,
    HB_EV_DEVICE_CONNECTED,
    HB_EV_DEVICE_DISCONNECTED,
    HB_EV_SCAN_STARTED,
    HB_EV_SCAN_DONE,
    HB_EV_SENSOR_UPDATE,
    HB_EV_APP_CRASHED,
    HB_EV_BATTERY,
    HB_EV_EVIDENCE_SAVED,
    HB_EV_PERM_DENIED,
    /* Q188: a grant published HB_EV_PERM_DENIED, so the listeners the comment promised
     * would have been told that every grant was a refusal. The event says what happened. */
    HB_EV_PERM_CHANGED,
    HB_EV_HW_ERROR,
    HB_EV_SCOPE_CHANGED,
    HB_EV_TICK,
    HB_EV_COUNT,
} hb_ev_type_t;

typedef struct {
    hb_ev_type_t type;
    uint32_t a;
    uint32_t b;
    char text[48];
} hb_event_t;

typedef void (*hb_ev_cb_t)(const hb_event_t *ev, void *ctx);

const char *hb_result_str(hb_result_t r);
