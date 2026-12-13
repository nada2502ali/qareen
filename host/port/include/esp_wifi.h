/* Item 9b's fixture: the netmgr is the one module that decides two things and returns one code, and nothing on the
 * host could reach it because three ESP-IDF headers are not in this tree. It uses exactly one of their symbols -
 * esp_wifi_get_mac - so this is that one declaration and nothing else. A stub header that carries more than the module
 * uses is a header that will disagree with the device one day. */
#pragma once
#include <stdint.h>

typedef enum { WIFI_IF_STA = 0, WIFI_IF_AP = 1 } wifi_interface_t;
typedef enum { WIFI_MODE_NULL = 0, WIFI_MODE_STA = 1, WIFI_MODE_AP = 2, WIFI_MODE_APSTA = 3 } wifi_mode_t;
typedef int esp_err_t;

esp_err_t esp_wifi_get_mac(wifi_interface_t iface, uint8_t mac[6]);
