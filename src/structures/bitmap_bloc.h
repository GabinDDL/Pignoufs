#ifndef BITMAP_BLOC_H
#define BITMAP_BLOC_H

#include "bloc_info.h"
#include <stdint.h>

struct bitmap_bloc_data {
    uint8_t blocs[EFFECTIVE_BLOC_SIZE];
};

struct bitmap_bloc {
    struct bloc_info info;
    struct bitmap_bloc_data data;
};

#endif // BITMAP_BLOC_H
