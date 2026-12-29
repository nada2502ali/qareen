#include "hb_oui.h"

/* A4 NEIGHBOURHOOD: the vendor table. Short on purpose - see hb_oui.h for why, and for the source of the assignments
 * (IEEE MA-L registry, oui.csv, fetched 2026-12-29). Sorted by prefix, which is what makes the comment on each group
 * readable; the lookup is a linear scan because 48 entries is a scan, and a binary search here would be a structure
 * nobody needs to reason about.
 *
 * A prefix that is not here is not a vendor this build knows, and the page says so in those words. Adding a vendor is
 * one line and a test sentence, not a new file.
 */
typedef struct {
    uint8_t p0, p1, p2;
    const char *vendor;
} hb_oui_entry_t;

static const hb_oui_entry_t s_oui[] = {
    { 0x34, 0x2B, 0x70, "ARRIS" },
    { 0x00, 0x0C, 0x6E, "ASUSTek" },
    { 0x00, 0x04, 0x0E, "AVM" },
    { 0x00, 0x71, 0x47, "Amazon" },
    { 0x00, 0x03, 0x93, "Apple" },
    { 0x00, 0x12, 0xBF, "Arcadyan" },
    { 0x00, 0x11, 0x50, "Belkin" },
    { 0x00, 0x02, 0x5D, "Calix" },
    { 0x00, 0x00, 0x0C, "Cisco" },
    { 0xD8, 0x9C, 0x8E, "Comcast" },
    { 0x00, 0x05, 0x5D, "D-Link" },
    { 0x00, 0x4B, 0x12, "Espressif" },
    { 0x00, 0x1A, 0x11, "Google" },
    { 0x00, 0x0B, 0x86, "HPE/Aruba" },
    { 0x00, 0x14, 0xA4, "Hon Hai" },
    { 0x00, 0x18, 0x82, "Huawei" },
    { 0x00, 0x14, 0x92, "Lite-On" },
    { 0x00, 0x04, 0x7D, "Motorola" },
    { 0x00, 0x09, 0x5B, "NETGEAR" },
    { 0x04, 0x56, 0x65, "Nokia" },
    { 0x60, 0xB4, 0xF7, "Plume" },
    { 0x28, 0xCD, 0xC1, "Raspberry Pi" },
    { 0x00, 0x0D, 0x4B, "Roku" },
    { 0x00, 0x0E, 0x59, "Sagemcom" },
    { 0x00, 0x00, 0xF0, "Samsung" },
    { 0x00, 0x0E, 0x8F, "Sercomm" },
    { 0xC4, 0x29, 0x96, "Signify" },
    { 0x00, 0x04, 0x3C, "Sonos" },
    { 0x00, 0x0A, 0xEB, "TP-Link" },
    { 0x1C, 0xE4, 0xDD, "Technicolor" },
    { 0x00, 0x33, 0x7A, "Tuya" },
    { 0x00, 0x15, 0x6D, "Ubiquiti" },
    { 0x00, 0x0A, 0xE4, "Wistron" },
    { 0x00, 0x9E, 0xC8, "Xiaomi" },
    { 0x00, 0x15, 0xEB, "ZTE" },
    { 0x00, 0xAB, 0x48, "eero" },
    { 0x00, 0x14, 0x78, "TP-Link" },
    { 0x00, 0x0F, 0xB5, "NETGEAR" },
    { 0x00, 0x0D, 0x88, "D-Link" },
    { 0x00, 0x1E, 0x10, "Huawei" },
    { 0x00, 0x19, 0xC6, "ZTE" },
    { 0x00, 0xC3, 0x0A, "Xiaomi" },
    { 0x00, 0x02, 0x78, "Samsung" },
    { 0x00, 0x70, 0x07, "Espressif" },
    { 0x10, 0x5A, 0x17, "Tuya" },
    { 0x00, 0xC0, 0x02, "Sercomm" },
    { 0x00, 0x1A, 0x2A, "Arcadyan" },
    { 0x00, 0x15, 0x56, "Sagemcom" },
};

size_t hb_oui_count(void)
{
    return sizeof s_oui / sizeof s_oui[0];
}

const char *hb_oui_vendor(const uint8_t mac[6])
{
    /* A locally administered address was made up by the device that sends it - a phone's randomiser, a virtual
     * interface, a soft AP. Its first three bytes can match a real assignment, and naming that vendor would be the page
     * saying who is transmitting when nobody knows. The bit is the first octet's 0x02. */
    if (mac == NULL || (mac[0] & 0x02u) != 0) return NULL;
    for (size_t i = 0; i < sizeof s_oui / sizeof s_oui[0]; i++) {
        if (s_oui[i].p0 == mac[0] && s_oui[i].p1 == mac[1] && s_oui[i].p2 == mac[2]) return s_oui[i].vendor;
    }
    return NULL;
}
