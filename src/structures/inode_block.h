#ifndef INODE_BLOCK_H
#define INODE_BLOCK_H

#include "../utils/hash.h"
#include "block_info.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
struct inode_block *get_init_free_inode_block();

/*
 * Retourne la valeur des flags corerspondant aux arguments
 */
uint32_t set_flags(int right_read, int right_write, int lock_read, int lock_write, int rep_or_file);

/*
 * Modify the inode name
 */
int change_name_file(struct inode_block *i, const char *name);

/*
 * Mise en place d'un inode de fichier alloué
 */
int set_init_file_inode_block(struct inode_block *i, uint32_t flags, const char *name);

/*
 * Mise en place des dates de dernier accès de l'inode
 */
int set_last_access_date_inode_block(struct inode_block *i);

/*
 * Mise en place des dates de dernier modification de l'inode
 */
int set_last_modification_date_inode_block(struct inode_block *i);

#endif // INODE_BLOC_H
