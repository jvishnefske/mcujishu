/* See limited_alloc.h. */
#include "limited_alloc.h"

#include <stdlib.h>

static int allocations_left = -1;

void limited_alloc_set_budget(int allocations) { allocations_left = allocations; }

void *limited_malloc(size_t size) {
    if (allocations_left == 0) {
        return NULL;
    }
    if (allocations_left > 0) {
        allocations_left--;
    }
    return malloc(size);
}

void limited_free(void *pointer) { free(pointer); }
