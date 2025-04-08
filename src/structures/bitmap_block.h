#ifndef BITMAP_BLOCK_H
#define BITMAP_BLOCK_H

#include "block_info.h"
#include <stdint.h>

struct bitmap_block_data {
    uint8_t blocs[EFFECTIVE_BLOCK_SIZE];
};

struct bitmap_block {
    struct block_info info;
    struct bitmap_block_data data;
};

#endif // BITMAP_BLOCK_H
