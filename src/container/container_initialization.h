#ifndef CONTAINER_INITIALIZATION_H
#define CONTAINER_INITIALIZATION_H

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../structures/allocatable_block.h"
#include "../structures/bitmap_block.h"
#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"
#include "container_lock.h"
#include "container_utils.h"

/**
 * Initialise le conteneur dans le fichier régulier à path, avec le nombre d'inodes et de blocs allouables
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocatable);

#endif // CONTAINER_INITIALIZATION_H
