#ifndef ADDRESS_BLOCK_H
#define ADDRESS_BLOCK_H

#include "block_info.h"
#include <stdint.h>

#define ADDRESS_BLOCK_LEN 1000

struct address_block_data {
    int address[ADDRESS_BLOCK_LEN];
};

struct address_block {
    struct block_info info;
    struct address_block_data data;
};

#endif // ADDRESS_BLOCK_H
