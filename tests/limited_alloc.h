/*
 * An allocator for cJSON's hooks that can be made to run out: C, like the
 * cJSON_Hooks interface it fills in (malloc-style functions on void *).
 */
#ifndef TESTS_LIMITED_ALLOC_H
#define TESTS_LIMITED_ALLOC_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Allocations that succeed before limited_malloc returns NULL; -1: no limit. */
void limited_alloc_set_budget(int allocations);
void *limited_malloc(size_t size);
void limited_free(void *pointer);

#ifdef __cplusplus
}
#endif

#endif
