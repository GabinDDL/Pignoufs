#include "bitmap_block.h"
#include "../utils/hash.h"
#include "../utils/int_utils.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

size_t get_nb_blocks_per_bitmap() {
    return CHAR_BIT * EFFECTIVE_BLOCK_SIZE;
}

struct bitmap_block **get_init_bitmaps_blocks_with_bitmaps(int32_t nb_bitmaps) {
    size_t block_size = get_block_size();
    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap();
    size_t bitmaps_len = (nb_bitmaps + nb_blocks_per_bitmap) / (nb_blocks_per_bitmap);

    struct bitmap_block **bm_blocks = malloc(sizeof(struct bitmap_bloc *) * bitmaps_len);
    for (unsigned i = 0; i < bitmaps_len; i++) {
        bm_blocks[i] = aligned_alloc(block_size, block_size);
        memset(bm_blocks[i], 0, block_size);
    }

    size_t tmp_non_free_blocks = nb_bitmaps + 1;

    for (unsigned i = 0; i < bitmaps_len; i++) {
        bm_blocks[i]->info.type = BitMap;
        if (tmp_non_free_blocks >= nb_blocks_per_bitmap) {
            tmp_non_free_blocks -= nb_blocks_per_bitmap; // Tout les blocs du bitmap ne sont pas libre
        } else {
            size_t non_free_blocks_remaining = tmp_non_free_blocks % CHAR_BIT;
            memset(bm_blocks[i]->data.blocks + (tmp_non_free_blocks / CHAR_BIT),
                   (1 << (CHAR_BIT - non_free_blocks_remaining)) - 1, 1); // On remplit l'octet de transition
            tmp_non_free_blocks = 0;
            memset(bm_blocks[i]->data.blocks + (tmp_non_free_blocks / CHAR_BIT) + 1, 0xFF,
                   MAX(EFFECTIVE_BLOCK_SIZE - (tmp_non_free_blocks / CHAR_BIT) - 1,
                       0)); // On remplit les autres octets pour des blocs libres
        }
        get_hash_of(&bm_blocks[i]->data, EFFECTIVE_BLOCK_SIZE, bm_blocks[i]->info.hash);
    }
    return bm_blocks;
}
struct bitmap_block *get_init_free_bitmap_block() {
    size_t block_size = get_block_size();

    struct bitmap_block *bm_block = aligned_alloc(block_size, block_size);
    memset(bm_block, 0, block_size);
    bm_block->info.type = BitMap;

    memset(bm_block->data.blocks, 0xFF, EFFECTIVE_BLOCK_SIZE); // Tout les blocs sont non alloués et libres

    get_hash_of(&bm_block->data, EFFECTIVE_BLOCK_SIZE, bm_block->info.hash);
    return bm_block;
}

void fill_unused_blocks_of_bitmap(struct bitmap_block *bitmap_block, int32_t nb_blocks) {
    if (bitmap_block == NULL) {
        return;
    }
    int32_t last_blocks = nb_blocks % get_nb_blocks_per_bitmap(); // Nombre de blocs du dernier bitmap
    if (last_blocks == 0) {
        return;
    }
    size_t id_transition_byte = (last_blocks - 1) / CHAR_BIT;
    if (last_blocks % CHAR_BIT != 0) {
        uint8_t mask = ((1 << (last_blocks % CHAR_BIT)) - 1)
                       << (CHAR_BIT - (last_blocks % CHAR_BIT)); // Pour masquer les blocs inutilisés de transition
        memset(bitmap_block->data.blocks + id_transition_byte, bitmap_block->data.blocks[id_transition_byte] & mask,
               1); // Remplace l'octet de transition
    }
    memset(bitmap_block->data.blocks + id_transition_byte + 1, 0,
           MAX(0, ((get_nb_blocks_per_bitmap() - last_blocks) /
                   CHAR_BIT))); // Change tout les dernier blocs inutilisés par 0
    get_hash_of(&bitmap_block->data, EFFECTIVE_BLOCK_SIZE, bitmap_block->info.hash);
}
