/* The crypto suite links hb_store.c, which logs; this stub keeps the suite from
 * pulling the whole logging subsystem into a signature test. */
#include <stdarg.h>
#include <stdio.h>
#include "hb_log.h"

void hb_log_write(hb_log_level_t level, const char *tag, const char *fmt, ...)
{
    va_list ap;
    (void)level; (void)tag;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
