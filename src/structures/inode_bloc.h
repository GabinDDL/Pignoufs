#ifndef INODE_BLOC_H
#define INODE_BLOC_H

#include "bloc_info.h"
#include <stdint.h>

#define INODE_NAME_LEN 256
#define INODE_NB_ADDRESS 900
#define INODE_EXTENSION_SIZE 120

struct inode_bloc_data {
    uint32_t flags;
    uint32_t size;
    uint32_t creation_date;
    uint32_t last_access_date;
    uint32_t last_modification_date;
    char name[INODE_NAME_LEN];
    int addresses[INODE_NB_ADDRESS];
    uint32_t double_interaction_bloc_nb;
    uint8_t extension[INODE_EXTENSION_SIZE];
};

struct inode_bloc {
    struct bloc_info info;
    struct inode_bloc_data data;
};

#endif // INODE_BLOC_H
