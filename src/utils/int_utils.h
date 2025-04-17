#ifndef INT_UTILS_H
#define INT_UTILS_H

#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>

#define MAX(a, b) ((a) > (b) ? (a) : (b))

bool is_numeric(const char *str);

#endif // INT_UTILS_H
