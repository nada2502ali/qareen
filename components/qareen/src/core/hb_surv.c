#include "hb_surv.h"

#include <string.h>

/* The prefixes, as the registry assigned them. One row per assignment, and the vendor string is the registry's
 * organization with its legal suffix dropped for a six-row page. */
static const hb_surv_row_t s_addr[] = {
    { { 0x0C, 0x75, 0xD2 }, "Hikvision", HB_CONF_HIGH, "registry assignment to Hangzhou Hikvision Digital Technology" },
    { { 0x54, 0x8C, 0x81 }, "Hikvision", HB_CONF_HIGH, "registry assignment to Hangzhou Hikvision Digital Technology" },
    { { 0x24, 0x48, 0x45 }, "Hikvision", HB_CONF_HIGH, "registry assignment to Hangzhou Hikvision Digital Technology" },
    { { 0xEC, 0xC8, 0x9C }, "Hikvision", HB_CONF_HIGH, "registry assignment to Hangzhou Hikvision Digital Technology" },
    { { 0x74, 0xC9, 0x29 }, "Dahua",     HB_CONF_HIGH, "registry assignment to Zhejiang Dahua Technology" },
    { { 0x6C, 0x1C, 0x71 }, "Dahua",     HB_CONF_HIGH, "registry assignment to Zhejiang Dahua Technology" },
    { { 0x08, 0xED, 0xED }, "Dahua",     HB_CONF_HIGH, "registry assignment to Zhejiang Dahua Technology" },
    { { 0xE0, 0x2E, 0xFE }, "Dahua",     HB_CONF_HIGH, "registry assignment to Zhejiang Dahua Technology" },
    { { 0xB8, 0xA4, 0x4F }, "Axis",      HB_CONF_HIGH, "registry assignment to Axis Communications" },
    { { 0x00, 0x40, 0x8C }, "Axis",      HB_CONF_HIGH, "registry assignment to Axis Communications" },
    { { 0xE8, 0x27, 0x25 }, "Axis",      HB_CONF_HIGH, "registry assignment to Axis Communications" },
    { { 0xAC, 0xCC, 0x8E }, "Axis",      HB_CONF_HIGH, "registry assignment to Axis Communications" },
    { { 0xD0, 0x3F, 0x27 }, "Wyze",      HB_CONF_HIGH, "registry assignment to Wyze Labs" },
    { { 0xF0, 0xC8, 0x8B }, "Wyze",      HB_CONF_HIGH, "registry assignment to Wyze Labs" },
    { { 0x80, 0x48, 0x2C }, "Wyze",      HB_CONF_HIGH, "registry assignment to Wyze Labs" },
    { { 0x7C, 0x78, 0xB2 }, "Wyze",      HB_CONF_HIGH, "registry assignment to Wyze Labs" },
    { { 0xE0, 0xA7, 0x00 }, "Verkada",   HB_CONF_HIGH, "registry assignment to Verkada" },
    { { 0x70, 0x1A, 0xD5 }, "Avigilon",  HB_CONF_HIGH, "registry assignment to Avigilon Alta" },
    { { 0x04, 0x57, 0x47 }, "GoPro",     HB_CONF_HIGH, "registry assignment to GoPro" },
    { { 0x24, 0x74, 0xF7 }, "GoPro",     HB_CONF_HIGH, "registry assignment to GoPro" },
    { { 0xD4, 0x32, 0x60 }, "GoPro",     HB_CONF_HIGH, "registry assignment to GoPro" },
    { { 0xF4, 0xDD, 0x9E }, "GoPro",     HB_CONF_HIGH, "registry assignment to GoPro" },
    { { 0xB4, 0x1E, 0x52 }, "Flock Safety", HB_CONF_HIGH, "registry assignment to Flock Safety, an ALPR vendor" },
    { { 0xF0, 0x55, 0x82 }, "Arashi Vision", HB_CONF_HIGH, "registry assignment to Arashi Vision, which ships Insta360" },
    { { 0x00, 0x25, 0xDF }, "Axon",      HB_CONF_HIGH, "registry assignment to Axon Enterprise, a body-camera vendor" },
    /* Tuya is here at Medium and not High: the registry assignment is Tuya's, but Tuya's modules ship in cameras, plugs,
     * bulbs and sensors alike, so the prefix says "a Tuya device", not "a camera". */
    { { 0x1C, 0x90, 0xFF }, "Tuya",      HB_CONF_MEDIUM, "registry assignment to Tuya, whose modules ship in cameras and in everything else" },
    { { 0xFC, 0x3C, 0xD7 }, "Tuya",      HB_CONF_MEDIUM, "registry assignment to Tuya, whose modules ship in cameras and in everything else" },
};

/* The default network names these brands ship. A name is the weakest evidence the page carries, so every row is Medium
 * at best and says so. */
static const struct { const char *prefix; const char *vendor; hb_conf_t tier; const char *evidence; } s_ssid[] = {
    { "IPC-",    "camera default name", HB_CONF_MEDIUM, "a default SSID several camera makers ship" },
    { "IPCAM-",  "camera default name", HB_CONF_MEDIUM, "a default SSID several camera makers ship" },
    { "GW_",     "camera default name", HB_CONF_MEDIUM, "a default SSID several camera makers ship" },
    { "HIKVISION", "Hikvision",         HB_CONF_MEDIUM, "the vendor's own name, which a person can type on any network" },
    { "DAHUA",   "Dahua",               HB_CONF_MEDIUM, "the vendor's own name, which a person can type on any network" },
};

const hb_surv_row_t *hb_surv_by_addr(const uint8_t mac[6])
{
    if (!mac) return NULL;
    /* A locally administered address is not a vendor's: bit 0x02 of the first octet is set by whoever made the address
     * up. hb_oui.c refuses it for the same reason, and this table refuses it for one more: an accusation about a room
     * cannot rest on an address the device chose for itself. */
    if (mac[0] & 0x02) return NULL;
    for (size_t i = 0; i < sizeof s_addr / sizeof s_addr[0]; i++)
        if (memcmp(s_addr[i].prefix, mac, 3) == 0) return &s_addr[i];
    return NULL;
}

bool hb_surv_by_ssid(const char *ssid, hb_surv_row_t *out)
{
    if (!ssid || !out) return false;
    for (size_t i = 0; i < sizeof s_ssid / sizeof s_ssid[0]; i++) {
        const size_t n = strlen(s_ssid[i].prefix);
        if (n && strncmp(ssid, s_ssid[i].prefix, n) == 0) {
            memset(out, 0, sizeof *out);
            out->vendor = s_ssid[i].vendor;
            out->tier = s_ssid[i].tier;
            out->evidence = s_ssid[i].evidence;
            return true;
        }
    }
    return false;
}

const hb_surv_row_t *hb_surv_row(size_t i)
{
    return i < sizeof s_addr / sizeof s_addr[0] ? &s_addr[i] : NULL;
}

size_t hb_surv_count(void) { return sizeof s_addr / sizeof s_addr[0]; }

const char *hb_surv_tier_name(hb_conf_t t)
{
    switch (t) {
    case HB_CONF_HIGH: return "High";
    case HB_CONF_MEDIUM: return "Medium";
    case HB_CONF_LOW: return "Low";
    default: return "none";
    }
}
