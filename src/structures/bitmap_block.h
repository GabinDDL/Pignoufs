#ifndef BITMAP_BLOC_H
#define BITMAP_BLOC_H

#include "block_info.h"
#include <stdint.h>

struct bitmap_bloc_data {
    uint8_t blocks[EFFECTIVE_BLOCK_SIZE];
};

struct bitmap_block {
    struct bitmap_bloc_data data;
    struct block_info info;
};

/**
 * Retourne le nombre de blocs qu'un bitmap peut référencer
 */
size_t get_nb_blocks_per_bitmap();

/**
 * Retourne les premiers bitmaps avec le superblock et les bitmaps comptées
 */
struct bitmap_block **get_init_bitmaps_blocks_with_bitmaps(int32_t nb_bitmaps);

/**
 * Retourne le bitmap d'initialisation avec seulement des allocated_blocks libre à l'intérieur
 */
struct bitmap_block *get_init_free_bitmap_block();

/**
 * Remplie la fin du bitmap avec les 0 des blocks non utilisés, considérant le nombre de blocks totals
 */
void fill_unused_blocks_of_bitmap(struct bitmap_block *bitmap_bloc, int32_t nb_blocks);

#endif // BITMAP_BLOC_H
