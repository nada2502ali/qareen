#ifndef LV_CONF_H
#define LV_CONF_H
#define LV_COLOR_DEPTH 32
#define LV_USE_OS LV_OS_NONE
#define LV_MEM_SIZE (2 * 1024 * 1024)
#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 0
#define LV_FONT_MONTSERRAT_10 1
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
/* Arabic, for the same reason the device has it: a check that cannot draw a shaped string cannot check one. The
 * direction is detected per string, so a Latin label is unaffected and an Arabic one is reordered. */
#define LV_USE_BIDI 1
#define LV_BIDI_DIR_AUTO 1
#define LV_USE_ARABIC_PERSIAN_CHARS 1
#define LV_USE_SNAPSHOT 1
#endif
