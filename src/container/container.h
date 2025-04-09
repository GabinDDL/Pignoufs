#ifndef CONTAINER_H
#define CONTAINER_H

#include "../structures/bitmap_block.h"
#include "../structures/block_info.h"
#include "../structures/super_block.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/**
 * Returns the number of bitmaps inside a file system with nb_blocks blocks
 */
int32_t get_nb_bitmaps(int32_t nb_blocks);

/**
 * Returns the number of blocks considering numbers of superbloc, bitmap, inode and allocable blocks.
 *
 */
int32_t get_nb_blocks(int32_t nb_inodes, int32_t nb_allocables);

/**
 * Create a container to the path which shouldn't already exist
 */
int create_container(char *path);

/**
 * Truncate the container with the number of blocks which should be inside it
 */
int truncate_container(int fd, int32_t nb_blocks);

/**
 * Write size init_block at place of the container fd
 */
int write_container_init_blocks(int fd, void *init_block, unsigned place, unsigned size);

/**
 * Init the superblock of fd container
 */
int init_superblock(int fd, int32_t nb_blocks, int32_t nb_inodes, int32_t nb_allocables);

/**
 * Init every bitmap blocks of fd container
 */
int init_bitmap_blocks(int fd, int32_t nb_blocks, int32_t nb_bitmaps);

/**
 * Initialize every blocks of fd container
 */
int init_container_blocks(int fd, int32_t nb_blocks, int32_t nb_bitmaps, int32_t nb_inodes, int32_t nb_allocables);

/**
 * Initialise le conteneur d'un fichier régulier considérant un chemin, le nombre d'inodes et blocs allouables voulu du
 * conteneur
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocables);

#endif // CONTAINER_H
