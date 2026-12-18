#pragma once
#include "hb_types.h"

// An application manifest plus its lifecycle hooks. Applications are registered
// once at boot; the manager owns state, permission gating and crash accounting.
typedef struct hb_app {
    const char *id;
    const char *name;
    const char *summary;
    hb_app_cat_t cat;
    uint32_t perms;        // required permission bits
    bool needs_scope;      // refuses to run without a confirmed assessment scope
    bool needs_confirm;    // refuses to start until the operator arms it
    const char *icon;      // icon key understood by the UI icon set
    hb_result_t (*start)(void);
    void (*stop)(void);
    void (*tick)(uint32_t dt_ms);
    lv_obj_t *(*view)(lv_obj_t *parent);   // builds the application screen
    /* Q715: a press that reached no action on this page. A page with no clickable member - the terminal on a board
     * where no character can arrive - still has to answer a press, and the answer is the page's own. Returns true when
     * it did something, so the input layer can say a press was answered rather than swallowed. */
    bool (*press)(void);
} hb_app_t;

hb_result_t hb_app_register(const hb_app_t *app);
size_t hb_app_count(void);
const hb_app_t *hb_app_at(size_t i);
const hb_app_t *hb_app_find(const char *id);
hb_result_t hb_app_launch(const char *id);
hb_result_t hb_app_stop(const char *id);
hb_result_t hb_app_refuse(const char *what);   // a start hook names the resource it could not get, then returns
                                               // HB_ERR_RESOURCE; the manager keeps it for the refusal page
const char *hb_app_refusal(void);              // the sentence for the refusal page, "" when the last launch worked
hb_result_t hb_app_arm(const char *id);      // confirmation step for gated apps
/* Every armed app loses its confirmation. Called when the thing the confirmation was given for ends - the scope, or the
 * app - so an arm cannot outlive its reason. */
void hb_app_disarm_all(const char *why);
bool hb_app_is_armed(const char *id);
hb_app_state_t hb_app_state(const char *id);
const char *hb_app_foreground(void);
void hb_app_set_foreground(const char *id);
void hb_app_tick(uint32_t dt_ms);
uint32_t hb_app_crashes(void);
/* The per-app accessor went with the audit's item 16: the page's FAILED word now follows hb_app_state(), and
 * nothing else read a per-app count. A count with no consumer is the shape this tree keeps finding. */
void hb_app_note_crash(const char *id);
const char *hb_cat_name(hb_app_cat_t c);
