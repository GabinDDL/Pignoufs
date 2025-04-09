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
struct inode_block *init_free_inode_block();

/*
 * Returns the code according to the given parameter
 * 0: neither read nor write (so "")
 * 1: read (so "r")
 * 2: write (so "w")
 * 3: read and write (so "rw")
 */
int translate_right_or_lock(char *c);

/*
 * Modify the inode name
 */
int change_name_file(struct inode_block *i, const char *name);

/*
 * Mise en place d'un inode de fichier alloué
 */
void set_init_inode_block(struct inode_block *i, char *right, char *lock, uint32_t date, int rep_or_file);

/*
 * Mise en place des dates de dernier accès de l'inode
 */
int set_last_access_date_inode_block(struct inode_block *i);

/*
 * Mise en place des dates de dernier modification de l'inode
 */
int set_last_modification_date_inode_block(struct inode_block *i);

#endif // INODE_BLOC_H
