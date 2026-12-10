#include "hb_panel.h"
#include "hb_board_profile.h"
#include "../src/core/hb_log.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

#define HB_LCD_HOST SPI2_HOST
#define HB_LCD_PCLK_HZ (40 * 1000 * 1000)

static esp_lcd_panel_handle_t s_panel;
static esp_lcd_panel_io_handle_t s_io;
static bool s_ready;
static int s_w, s_h;

static void gpio_out(int pin, int level)
{
    if (pin < 0) return;
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&cfg);
    gpio_set_level(pin, level);
}

void hb_panel_backlight(bool on)
{
    const hb_board_profile_t *p = hb_profile_active();
    if (p && p->bl >= 0) gpio_set_level(p->bl, on ? 1 : 0);
}

bool hb_panel_ready(void) { return s_ready; }
int hb_panel_width(void) { return s_w; }
int hb_panel_height(void) { return s_h; }

static hb_result_t panel_spi(const hb_board_profile_t *p)
{
    /* The bus belongs to the board bring-up (hb_hal_init), which sizes it for
     * this panel's largest flush. Initialising it here as well meant two owners
     * and two limits for one host: the second call got "already installed", was
     * tolerated by design, and the panel then drew through a bus whose limit may
     * have been a radio frame. The panel is a client. */
    esp_err_t e;

    esp_lcd_panel_io_spi_config_t io_cfg = {
        .cs_gpio_num = p->cs,
        .dc_gpio_num = p->dc,
        .spi_mode = 0,
        .pclk_hz = HB_LCD_PCLK_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    e = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)HB_LCD_HOST, &io_cfg, &s_io);
    if (e != ESP_OK) {
        HB_LOGE("panel", "spi panel io failed: %s", esp_err_to_name(e));
        return HB_ERR;
    }
    return HB_OK;
}

static hb_result_t panel_i80(const hb_board_profile_t *p)
{
    esp_lcd_i80_bus_handle_t bus = NULL;
    esp_lcd_i80_bus_config_t bus_cfg = {
        .dc_gpio_num = p->dc,
        .wr_gpio_num = p->wr,
        .clk_src = LCD_CLK_SRC_PLL160M,
        .bus_width = HB_PANEL_DATA_PINS,
        .max_transfer_bytes = p->width * 80 * 2,
    };
    for (int i = 0; i < HB_PANEL_DATA_PINS; i++) bus_cfg.data_gpio_nums[i] = p->data[i];

    esp_err_t e = esp_lcd_new_i80_bus(&bus_cfg, &bus);
    if (e != ESP_OK) {
        HB_LOGE("panel", "i80 bus failed: %s", esp_err_to_name(e));
        return HB_ERR;
    }

    esp_lcd_panel_io_i80_config_t io_cfg = {
        .cs_gpio_num = p->cs,
        .pclk_hz = 16 * 1000 * 1000,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_levels = {
            .dc_idle_level = 0,
            .dc_cmd_level = 0,
            .dc_dummy_level = 0,
            .dc_data_level = 1,
        },
    };
    e = esp_lcd_new_panel_io_i80(bus, &io_cfg, &s_io);
    if (e != ESP_OK) {
        HB_LOGE("panel", "i80 panel io failed: %s", esp_err_to_name(e));
        return HB_ERR;
    }
    return HB_OK;
}

hb_result_t hb_panel_init(void)
{
    const hb_board_profile_t *p = hb_profile_active();
    s_ready = false;
    s_w = s_h = 0;

    if (!p || p->panel_bus == HB_PANEL_NONE) {
        HB_LOGW("panel", "profile %s has no panel driver", p ? p->id : "?");
        return HB_ERR_NO_HW;
    }

    if (p->bl >= 0) gpio_out(p->bl, 0);       // backlight off until the panel is up
    /* Q601: the peripheral rail, raised before the panel driver is called because the vendor's pin table for the
     * t-display-s3 says GPIO15 is the power control and the LCD does not work at all until it is driven high. The
     * ORDER here is what the vendor asks for, and that is all this line can claim: no board has confirmed the rail
     * comes up in time, because the harness has no panel to go dark. A host frame that draws a perfect screen says
     * nothing about this call - it is the one thing on this path a frame cannot prove. */
    if (p->pwr_en >= 0) gpio_out(p->pwr_en, 1);

    hb_result_t r = (p->panel_bus == HB_PANEL_ST7789_I80) ? panel_i80(p) : panel_spi(p);
    if (r != HB_OK) return r;

    esp_lcd_panel_dev_config_t dev_cfg = {
        .reset_gpio_num = (p->no_reset || p->rst < 0) ? -1 : p->rst,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    esp_err_t e = esp_lcd_new_panel_st7789(s_io, &dev_cfg, &s_panel);
    if (e != ESP_OK) {
        HB_LOGE("panel", "st7789 attach failed: %s", esp_err_to_name(e));
        return HB_ERR;
    }

    esp_lcd_panel_reset(s_panel);
    esp_lcd_panel_init(s_panel);
    esp_lcd_panel_invert_color(s_panel, p->invert);
    esp_lcd_panel_swap_xy(s_panel, p->swap_xy);
    esp_lcd_panel_mirror(s_panel, p->mirror_x, p->mirror_y);
    esp_lcd_panel_set_gap(s_panel, 0, 0);
    esp_lcd_panel_disp_on_off(s_panel, true);
    hb_panel_backlight(true);

    s_w = p->width;
    s_h = p->height;
    s_ready = true;
    HB_LOGI("panel", "%s %dx%d st7789 over %s", p->id, s_w, s_h,
            p->panel_bus == HB_PANEL_ST7789_I80 ? "8-bit parallel" : "spi");
    return HB_OK;
}

void hb_panel_flush(int x1, int y1, int x2, int y2, const void *px)
{
    if (!s_ready || !s_panel || !px) return;
    esp_lcd_panel_draw_bitmap(s_panel, x1, y1, x2, y2, px);
}
