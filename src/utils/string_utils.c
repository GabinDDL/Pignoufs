#include "string_utils.h"

bool contains(char **list, int size, char *str) {
    if (list == NULL || str == NULL || size <= 0)
        return false;

    for (int i = 0; i < size; i++) {
        if (list[i] && strcmp(list[i], str) == 0) {
            return true;
        }
    }
    return false;
}