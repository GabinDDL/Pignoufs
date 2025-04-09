#ifndef INODE_BLOCK_H
#define INODE_BLOCK_H

#include "../utils/hash.h"
#include "block_info.h"

#define INODE_NAME_LEN 256
#define INODE_NB_ADDRESS 900
#define INODE_EXTENSION_SIZE 120

struct inode_block_data {
    uint32_t flags;
    uint32_t size;
    uint32_t creation_date;
    uint32_t last_access_date;
    uint32_t last_modification_date;
    char name[INODE_NAME_LEN];
    int addresses[INODE_NB_ADDRESS];
    uint32_t double_interaction_block_nb;
    uint8_t extension[INODE_EXTENSION_SIZE];
};

struct inode_block {
    struct block_info info;
    struct inode_block_data data;
};

/*
 * Returns the initialization of an inode block
 */
struct inode_block *get_init_inode_block(uint32_t flags);

/*
 * Returns the code according to the given parameter
 * 0: neither read nor write (so "")
 * 1: read (so "r")
 * 2: write (so "w")
 * 3: read and write (so "rw")
 */
// int translate_right_or_lock(char *c);

/*
 * Modify the inode name
 */
int inode_block_name(struct inode_block *i, const char *name);

#endif // INODE_BLOC_H
