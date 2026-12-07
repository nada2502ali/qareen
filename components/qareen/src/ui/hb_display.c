#include "hb_display.h"
#include <string.h>
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include "hb_log.h"
#include "hb_panel.h"
#include "hb_hal.h"
#include "hb_board_profile.h"

static void hb_display_input_init(void);

// LVGL port. The resolution and the panel come from the active board profile;
// a board with no panel driver still runs, headless, and says so.
#define BUF_LINES  60

static lv_display_t *s_disp;
static uint16_t *s_buf1, *s_buf2;
static volatile uint32_t s_frames;

static int s_w = 800, s_h = 480;

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    if (hb_panel_ready())
        hb_panel_flush(area->x1, area->y1, area->x2 + 1, area->y2 + 1, px_map);
    s_frames++;
    lv_display_flush_ready(disp);
}

static void tick_cb(void *arg)
{
    (void)arg;
    lv_tick_inc(2);
}

hb_result_t hb_display_init(void)
{
    lv_init();
    hb_result_t pr = hb_panel_init();
    if (pr == HB_OK && hb_panel_width() > 0) {
        s_w = hb_panel_width();
        s_h = hb_panel_height();
    } else {
        HB_LOGW("disp", "no panel driver (%d), running headless at %dx%d", (int)pr, s_w, s_h);
    }
    size_t px = (size_t)s_w * BUF_LINES;
    s_buf1 = heap_caps_malloc(px * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    s_buf2 = s_buf1 ? heap_caps_malloc(px * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;
    if (!s_buf1) {
        /* No PSRAM on this part: ask for one buffer, not two. Two 96 KB requests
         * out of internal RAM fail on a board without PSRAM, and the code then
         * carried on to build the UI against a display that was never created.
         * LVGL renders correctly with a single buffer. */
        s_buf1 = heap_caps_malloc(px * sizeof(uint16_t), MALLOC_CAP_8BIT);
        s_buf2 = NULL;
    }
    if (!s_buf1) {
        HB_LOGE("disp", "no draw buffer for %dx%d, the UI will not be built", s_w, s_h);
        return HB_ERR_NO_HW;
    }

    s_disp = lv_display_create(s_w, s_h);
    lv_display_set_flush_cb(s_disp, flush_cb);
    lv_display_set_buffers(s_disp, s_buf1, s_buf2, px * sizeof(uint16_t), LV_DISPLAY_RENDER_MODE_PARTIAL);

    const esp_timer_create_args_t ta = { .callback = tick_cb, .name = "lv_tick" };
    esp_timer_handle_t th;
    if (esp_timer_create(&ta, &th) == ESP_OK) esp_timer_start_periodic(th, 2000);
    HB_LOGI("disp", "%dx%d, %u KB per draw buffer (%s), panel=%d", s_w, s_h,
            (unsigned)(px * 2 / 1024), s_buf2 ? "double" : "single", (int)hb_panel_ready());
    hb_display_input_init();
    return HB_OK;
}

void hb_display_tick(void) { lv_timer_handler(); }

// --- input ------------------------------------------------------------------
// An encoder with a push switch: turn moves focus, press activates it. LVGL's
// encoder indev does the focus arithmetic; the HAL only reports what the person
// did. A board with no control surface creates no device, and the UI keeps
// working with whatever is on screen.

static lv_indev_t *s_indev;

static void indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    hb_input_state_t st;
    hb_hal_input_poll(&st);
    data->enc_diff = st.ticks;
    data->state = st.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
    if (st.pressed_edge) data->continue_reading = false;
}

static void hb_display_input_init(void)
{
    hb_hal_input_init();
    if (!hb_hal_input_present()) return;
    s_indev = lv_indev_create();
    lv_indev_set_type(s_indev, LV_INDEV_TYPE_ENCODER);
    lv_indev_set_read_cb(s_indev, indev_read_cb);
    lv_indev_set_long_press_time(s_indev, 600);
    HB_LOGI("disp", "encoder indev ready");
}

void hb_display_attach_group(lv_group_t *g)
{
    if (s_indev && g) lv_indev_set_group(s_indev, g);
}
