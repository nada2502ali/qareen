// Q383 closed: the host has no NVS, so this header and host/tests/stub_nvs.c are the fake the config
// suite measures against. It declares only what hb_config.c uses, and the fake records the calls
// it receives - the point of the suite is that no erase happens on a boot path, which is a fact
// about calls, not about a return value.
#ifndef HB_HOST_NVS_H
#define HB_HOST_NVS_H
#include <stdint.h>
#include <stddef.h>

#ifndef HB_HOST_ESP_ERR
#define HB_HOST_ESP_ERR
typedef int esp_err_t;
#endif

#define ESP_OK                          0
#define ESP_FAIL                        -1
#define ESP_ERR_NVS_NO_FREE_PAGES       0x110D
#define ESP_ERR_NVS_NEW_VERSION_FOUND   0x1110
#define ESP_ERR_NVS_NOT_FOUND           0x1102

typedef uint32_t nvs_handle_t;
typedef enum { NVS_READONLY = 0, NVS_READWRITE = 1 } nvs_open_mode_t;

esp_err_t nvs_open(const char *name, nvs_open_mode_t open_mode, nvs_handle_t *out_handle);
void      nvs_close(nvs_handle_t handle);
esp_err_t nvs_get_u8(nvs_handle_t h, const char *key, uint8_t *out);
esp_err_t nvs_get_i32(nvs_handle_t h, const char *key, int32_t *out);
esp_err_t nvs_set_u8(nvs_handle_t h, const char *key, uint8_t v);
esp_err_t nvs_set_i32(nvs_handle_t h, const char *key, int32_t v);
esp_err_t nvs_set_str(nvs_handle_t h, const char *key, const char *v);
esp_err_t nvs_get_str(nvs_handle_t h, const char *key, char *out, size_t *len);
esp_err_t nvs_erase_all(nvs_handle_t h);
esp_err_t nvs_commit(nvs_handle_t h);

void      nvs_fake_reset(void);
void      nvs_fake_init_error(esp_err_t e);
int       nvs_fake_erases(void);
int       nvs_fake_erase_all_calls(void);
int       nvs_fake_opens(void);
#endif
