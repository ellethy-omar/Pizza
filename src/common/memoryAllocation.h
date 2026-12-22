/* memoryAllocation.h - shared checked allocation.
 *
 * Every function here either succeeds or prints "out of memory" and exits
 * with status 2, so callers never test for NULL. Blocks come from malloc or
 * realloc and are released with free(). */
#ifndef MEMORY_ALLOCATION_H
#define MEMORY_ALLOCATION_H

#include <stddef.h>

void *xmalloc(size_t size);
void *xrealloc(void *old, size_t size); /* old may be NULL */
char *xstrdup(const char *s);           /* s must not be NULL */

/* Makes room for one more item in a growing array and returns the array,
 * which may have moved. When count == *capacity the capacity doubles, or
 * becomes `initial` if it was 0; otherwise nothing changes.
 *
 *     items = grow_array(items, count, &capacity, 4, sizeof *items);
 *     items[count++] = item;
 */
void *grow_array(void *items, int count, int *capacity, int initial, size_t item_size);

#endif /* MEMORY_ALLOCATION_H */
