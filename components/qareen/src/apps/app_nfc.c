#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect_id.h"

static lv_obj_t *s_uid;

static lv_obj_t *s_poll;   /* the page's only action, so the one press that cannot work can be stopped */

static void poll_cb(lv_event_t *e)
{
    (void)e;
    // The reader is on a shared bus, so it is claimed for the duration of the
    // poll and the refusal is shown, not swallowed: "not found" with no
    // explanation is how a bus collision looks to a person.
    hb_lease_t lease;
    if (hb_hal_radio_acquire("nfc-lab", HB_RADIO_NFC, HB_EFFECT_RADIO_RX, 0, &lease) != HB_OK) {
        lv_label_set_text_fmt(s_uid, "radio busy: %s", hb_hal_radio_owner());
        lv_obj_set_style_text_color(s_uid, hb_hex(HB_C_WARN), 0);
        return;
    }
    char uid[40] = "";
    const hb_result_t r = hb_hal_nfc_poll(uid, sizeof(uid));
    hb_hal_radio_release(&lease);
    /* Q564: one sentence named two different facts and blamed the tag for the build. Each answer now says what
     * happened: a uid, no reader on this board, or a reader whose polling is not in this build - and in that last
     * case the button stops being live, because a press that cannot work is the defect, not the sentence. */
    if (r == HB_OK) {
        lv_label_set_text(s_uid, uid);
        lv_obj_set_style_text_color(s_uid, hb_hex(HB_C_OK), 0);
    } else if (r == HB_ERR_NO_HW) {
        lv_label_set_text(s_uid, "no reader on this board");
        lv_obj_set_style_text_color(s_uid, hb_hex(HB_C_WARN), 0);
    } else if (r == HB_ERR_NO_TAG) {
        /* The poll ran and the field is empty. The button stays live: holding a tag to the reader
         * and pressing again is the next thing the person does, and a disabled button would be the
         * page telling them the poll is broken. */
        lv_label_set_text(s_uid, "no tag in the field");
        lv_obj_set_style_text_color(s_uid, hb_hex(HB_C_WARN), 0);
    } else if (r == HB_ERR_READER) {
        lv_label_set_text(s_uid, "the reader did not answer");
        lv_obj_set_style_text_color(s_uid, hb_hex(HB_C_WARN), 0);
    } else {
        lv_label_set_text_fmt(s_uid, "reader detected: %s", hb_result_name(r));
        lv_obj_set_style_text_color(s_uid, hb_hex(HB_C_WARN), 0);
        if (s_poll) {
            lv_obj_add_state(s_poll, LV_STATE_DISABLED);
            lv_obj_set_user_data(s_poll, (void *)"the reader is detected and polling is not enabled in this build");
        }
    }
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the rows and both notes
    // live in the scrollable list, so the poll button stays on the page on a
    // 135 px board instead of being pushed under the fold by the caveat.
    bool present = hb_hal_nfc_present();
    lv_obj_t *bar = hb_app_bar(parent);
    s_poll = hb_button(bar, "POLL TAG", HB_C_BLUE, poll_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "READER", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_move_to_index(p, 0);

    hb_app_row(body, "PN532", present ? "detected on I2C" : "not present", present ? HB_C_OK : HB_C_WARN);
    hb_app_row(body, "Poll", present ? "106 kbps type A" : "no reader", present ? HB_C_TXT2 : HB_C_DISABLED);
    hb_app_row(body, "Emulation", "not implemented", HB_C_DISABLED);
    s_uid = hb_app_note(body, "press poll", HB_C_TXT2);
    hb_app_note(body, "Reading a UID is the limit here. Cloning credentials or bypassing access control is not "
                      "part of this firmware.", HB_C_TXT2);
    hb_app_body_fit(body);
    return p;
}

static const hb_app_t APP = {
    .id = "nfc", .name = "NFC Lab", .summary = "PN532 reader: UID only",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_NFC, .icon = "nfc", .view = view,
};

void hb_app_nfc_register(void) { hb_app_register(&APP); }
