#include "super_block.h"
#include "../utils/hash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct super_block *get_init_super_block(int32_t nb_b, int32_t nb_i, int32_t nb_a) {
    size_t block_size = get_block_size();
    struct super_block *sp_block = aligned_alloc(block_size, block_size); // Aligne avec les autres blocs
    memset(sp_block, 0, block_size);                                      // Les autres valeurs sont des 0
    sp_block->info.type = Super;

    char m[sizeof(sp_block->data.magic)] = "pignoufs"; // valeur magique
    memmove(sp_block->data.magic, m, sizeof(sp_block->data.magic));

    sp_block->data.nb_b = nb_b;
    sp_block->data.nb_i = nb_i;
    sp_block->data.nb_a = nb_a;
    sp_block->data.nb_l = nb_a;
    sp_block->data.nb_f = 0;

    get_hash_of(&sp_block->data, EFFECTIVE_BLOCK_SIZE, sp_block->info.hash);

    return sp_block;
}
