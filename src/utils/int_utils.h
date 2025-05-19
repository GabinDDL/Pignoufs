#ifndef INT_UTILS_H
#define INT_UTILS_H

#include <stdbool.h>
#include <stdlib.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))

bool is_numeric(const char *str);
int compare_ints(const void *a, const void *b);
bool is_sorted(int *t, size_t size);

#endif // INT_UTILS_H
