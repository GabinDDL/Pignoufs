#ifndef INODE_BLOCK_H
#define INODE_BLOCK_H

#include "block_info.h"
#include <stdint.h>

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

#endif // INODE_BLOCK_H
