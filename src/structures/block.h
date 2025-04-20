#ifndef BLOCK_H
#define BLOCK_H

#include "block_info.h"

struct block_data {
    char data[EFFECTIVE_BLOCK_SIZE];
};

struct block {
    struct block_info info;
    struct block_data data;
};

#endif // BLOCK_H
