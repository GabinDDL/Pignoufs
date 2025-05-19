#ifndef SUPER_BLOCK_H
#define SUPER_BLOCK_H

#include "block_info.h"
#include <stdint.h>

#define MAGIC_NUMBER_SIZE 8
#define SUPER_BLOCK_ZERO 3972

#define MAGIC_NUMBER "pignoufs"

struct super_block_data {
    char magic[MAGIC_NUMBER_SIZE];
    int32_t nb_b;
    int32_t nb_i;
    int32_t nb_a;
    int32_t nb_l;
    int32_t nb_f;
    char zero[SUPER_BLOCK_ZERO];
};

struct super_block {
    struct super_block_data data;
    struct block_info info;
};

/**
 * Retourne la valeur initiale d'un superblock, considérant son nombre de blocs totales, son nombre de inode_block et de
 * address_block
 */
struct super_block *get_init_super_block(int32_t nb_b, int32_t nb_i, int32_t nb_a);

#endif // SUPER_BLOCK_H
