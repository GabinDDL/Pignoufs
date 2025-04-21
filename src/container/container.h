#ifndef CONTAINER_H
#define CONTAINER_H

#include "../structures/allocatable_block.h"
#include "../structures/bitmap_block.h"
#include "../structures/block.h"
#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"
#include "../utils/int_utils.h"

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

/**
 * Alloue un block d'inode dans les bitmaps en augmentant le nombre de fichiers alloués en donnant son nom
 */
int allocate_inode_block(int fd, const char *name);

/**
 * Désalloue le block d'inode à l'addresse addr si il est valide dans les bitmaps en diminuant le nombre de fichiers
 * alloués
 */
int deallocate_inode_block(int fd, const char *name);

/**
 * Alloue une liste de blocs allouables de taille size et renvoie les adresses
 */
int *allocate_allocatable_block_list(int fd, size_t size, BLOCK_TYPE *types);

/**
 * Désalloue une liste de blocs allouables si celle-ci est triée et les adresses valides
 * et si elles le sont, désalloue celles qui sont non libres
 */
int deallocate_allocatable_blocks(int fd, int *block_addrs, size_t size);

#endif // CONTAINER_H
