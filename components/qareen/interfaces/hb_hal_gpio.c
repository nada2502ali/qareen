#include "hb_hal.h"
#include "driver/gpio.h"

hb_result_t hb_hal_gpio_config(int pin, bool output)
{
    if (pin < 0 || pin > 48) return HB_ERR_ARG;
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
    if (pin < 0 || pin > 48) return HB_ERR_ARG;
    return gpio_set_level((gpio_num_t)pin, level ? 1 : 0) == ESP_OK ? HB_OK : HB_ERR;
}

hb_result_t hb_hal_gpio_read(int pin, int *level)
{
    if (pin < 0 || pin > 48 || !level) return HB_ERR_ARG;
    *level = gpio_get_level((gpio_num_t)pin);
    return HB_OK;
}
