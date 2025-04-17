#include "int_utils.h"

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
