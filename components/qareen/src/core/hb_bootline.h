#pragma once

/* Item 6: the line a log copied off a device is attributed by - which image, which boot. One function because two
 * callers need the same string: the boot path that logs it and the suite that asserts what it carries. */
void hb_boot_line_log(const char *board, const char *profile, unsigned apps);
