#include "block_info.h"

#include <stdio.h>

size_t get_block_size() {
    size_t s = sizeof(struct block_info) + EFFECTIVE_BLOCK_SIZE;
    return s;
}
