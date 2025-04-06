#ifndef BITMAP_BLOC_H
#define BITMAP_BLOC_H

#include "block_info.h"
#include <stdint.h>

struct bitmap_bloc_data {
    uint8_t blocks[EFFECTIVE_BLOCK_SIZE];
};

struct bitmap_block {
    struct block_info info;
    struct bitmap_bloc_data data;
};

/**
 * Returns the number of blocks that a bitmap can reference
 */
size_t get_nb_blocks_per_bitmap();

/**
 * Returns first init bitmaps with super bloc and bitmaps counted
 */
struct bitmap_block **get_init_bitmaps_blocks_with_bitmaps(int32_t nb_bitmaps);

/**
 * Returns init bitmap with only free allocated blocks inside
 */
struct bitmap_block *get_init_free_bitmap_block();

/**
 * Fills the unused end of bitmap with 0.
 */
void fill_unused_blocks_of_bitmap(struct bitmap_block *bitmap_bloc, int32_t nb_blocks);

#endif // BITMAP_BLOC_H
