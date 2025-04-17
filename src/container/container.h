#ifndef CONTAINER_H
#define CONTAINER_H

#include "../structures/allocatable_block.h"
#include "../structures/bitmap_block.h"
#include "../structures/block.h"
#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define NB_THREAD_CAN_USE 4

/**
 * Initialise le conteneur dans le fichier régulier à path, avec le nombre d'inodes et de blocs allouables
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocatable);


/**
 * Monte le conteneur pour les sémaphores destinés à verrouiller les blocs si mount à true
 * Démonte les sémaphores sinon
 */
int manage_container_mount(char *path, bool mount);

#endif // CONTAINER_H
