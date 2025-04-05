#include "super_block.h"
#include "../utils/hash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct super_block *get_init_super_block(int32_t nb_b, int32_t nb_i, int32_t nb_a) {
    size_t block_size = get_bloc_size();
    struct super_block *sp_block = aligned_alloc(block_size, block_size); // Align with other blocks
    memset(sp_block, 0, block_size);                                    // Other values are 0
    sp_block->info.type = SuperBlock;

    char m[sizeof(sp_block->data.magic)] = "pignoufs"; // magic value
    memmove(sp_block->data.magic, m, sizeof(sp_block->data.magic));

    sp_block->data.nb_b = nb_b;
    sp_block->data.nb_i = nb_i;
    sp_block->data.nb_a = nb_a;
    sp_block->data.nb_l = nb_a;
    sp_block->data.nb_f = 0;

    get_hash_of(&sp_block->data, EFFECTIVE_BLOCK_SIZE, sp_block->info.hash);

    return sp_block;
}
