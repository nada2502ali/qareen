#include "hb_hal.h"
#include "../src/core/hb_log.h"
#include "../src/core/hb_pinmap.h"
#include "driver/gpio.h"

hb_result_t hb_hal_gpio_config(int pin, bool output)
{
    /* Q421 closed: the chip's own lines are not the header's to drive either - the flash, the strapping pins and the USB
     * PHY are all inside the number range, and the refusal names which one it is. */
    const char *why = NULL;
    if (!hb_pin_drivable(pin, &why)) {
        HB_LOGW("gpio", "pin %d is %s", pin, why);
        return HB_ERR_ARG;
    }
    /* A pin the board already uses is not the header's to drive: configuring it
     * here would take it away from the keyboard, the panel or the ADC that the
     * same boot set up (N1). The refusal names the owner so the caller can say
     * why rather than showing a dead row. */
    if (hb_hal_pin_claimed(pin)) {
        HB_LOGW("gpio", "pin %d is held by %s", pin, hb_hal_pin_owner(pin));
        return HB_ERR_BUSY;
    }
    gpio_config_t c = {
        .pin_bit_mask = 1ULL << pin,
        .mode = output ? GPIO_MODE_INPUT_OUTPUT : GPIO_MODE_INPUT,
        .pull_up_en = output ? GPIO_PULLUP_DISABLE : GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    return gpio_config(&c) == ESP_OK ? HB_OK : HB_ERR;
}

hb_result_t hb_hal_gpio_write(int pin, int level)
{
    const char *why = NULL;
    if (!hb_pin_drivable(pin, &why)) {
        HB_LOGW("gpio", "pin %d is %s", pin, why);
        return HB_ERR_ARG;
    }
    return gpio_set_level((gpio_num_t)pin, level ? 1 : 0) == ESP_OK ? HB_OK : HB_ERR;
}

hb_result_t hb_hal_gpio_read(int pin, int *level)
{
    const char *why = NULL;
    if (!level) return HB_ERR_ARG;
    if (!hb_pin_drivable(pin, &why)) {
        HB_LOGW("gpio", "pin %d is %s", pin, why);
        return HB_ERR_ARG;
    }
    *level = gpio_get_level((gpio_num_t)pin);
    return HB_OK;
}
