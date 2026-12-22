/* memoryAllocation.c - see memoryAllocation.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "memoryAllocation.h"

void *xrealloc(void *old, size_t size)
{
    void *p = realloc(old, size);
    if (p == NULL)
    {
        fprintf(stderr, "pizza: out of memory\n");
        exit(2);
    }
    return p;
}

void *xmalloc(size_t size)
{
    return xrealloc(NULL, size);
}

char *xstrdup(const char *s)
{
    size_t size = strlen(s) + 1;
    return memcpy(xmalloc(size), s, size);
}

void *grow_array(void *items, int count, int *capacity, int initial, size_t item_size)
{
    if (count < *capacity)
        return items;
    *capacity = *capacity ? 2 * *capacity : initial;
    return xrealloc(items, (size_t)*capacity * item_size);
}
