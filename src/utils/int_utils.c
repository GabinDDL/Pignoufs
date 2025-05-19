#include "int_utils.h"

#include <ctype.h>
#include <stdio.h>

bool is_numeric(const char *str) {
    while (isspace(*str)) {
        str++;
    }
    if (*str == '+' || *str == '-') {
        str++;
    }
    if (!isdigit(*str)) {
        return false;
    }
    while (isdigit(*str)) {
        str++;
    }
    while (isspace(*str)) {
        str++;
    }
    return *str == '\0';
}

int compare_ints(const void *a, const void *b) {
    int int_a = *(const int *)a;
    int int_b = *(const int *)b;
    return (int_a > int_b) - (int_a < int_b);
}

bool is_sorted(int *t, size_t size) {
    for (size_t i = 1; i < size; ++i) {
        if (t[i - 1] > t[i]) {
            return false;
        }
    }
    return true;
}
