// Q383: the NVS fake. It records every call hb_config.c makes, because the defect this suite
// exists for is a call that happened - nvs_flash_erase() on a boot path - and a return value
// alone cannot show whether it did.
#include "nvs.h"
#include "nvs_flash.h"
#include <string.h>

static esp_err_t s_init_error;
static int s_erases, s_erase_all, s_opens;

void nvs_fake_reset(void) { s_init_error = ESP_OK; s_erases = 0; s_erase_all = 0; s_opens = 0; }
void nvs_fake_init_error(esp_err_t e) { s_init_error = e; }
int nvs_fake_erases(void) { return s_erases; }
int nvs_fake_erase_all_calls(void) { return s_erase_all; }
int nvs_fake_opens(void) { return s_opens; }

esp_err_t nvs_flash_init(void)
{
    const esp_err_t e = s_init_error;
    s_init_error = ESP_OK;
    return e;
}

esp_err_t nvs_flash_erase(void) { s_erases++; return ESP_OK; }

esp_err_t nvs_open(const char *name, nvs_open_mode_t mode, nvs_handle_t *out)
{
    (void)name; (void)mode;
    s_opens++;
    if (out != NULL) *out = 1;
    return ESP_OK;
}
void nvs_close(nvs_handle_t h) { (void)h; }
esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *o) { (void)h; (void)k; (void)o; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_get_i32(nvs_handle_t h, const char *k, int32_t *o) { (void)h; (void)k; (void)o; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t v) { (void)h; (void)k; (void)v; return ESP_OK; }
esp_err_t nvs_set_i32(nvs_handle_t h, const char *k, int32_t v) { (void)h; (void)k; (void)v; return ESP_OK; }
esp_err_t nvs_set_str(nvs_handle_t h, const char *k, const char *v) { (void)h; (void)k; (void)v; return ESP_OK; }
esp_err_t nvs_get_str(nvs_handle_t h, const char *k, char *o, size_t *l) { (void)h; (void)k; (void)o; (void)l; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_erase_all(nvs_handle_t h) { (void)h; s_erase_all++; return ESP_OK; }
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
