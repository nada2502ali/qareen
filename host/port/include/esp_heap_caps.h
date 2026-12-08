#pragma once
#include <stddef.h>
/* Fixed values: the clock and the heap are the two inputs a frame must not read from the
 * machine it renders on. A suite that needs a different heap sets it through the setter. */
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM   2
size_t heap_caps_get_total_size(int caps);
size_t heap_caps_get_free_size(int caps);
size_t heap_caps_get_minimum_free_size(int caps);
void   qshim_set_heap(size_t total, size_t freeb, size_t low);
