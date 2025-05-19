#ifndef CONTAINER_ALLOCATION_H
#define CONTAINER_ALLOCATION_H

#include "../structures/block_info.h"
#include "container_load.h"

#include <stdlib.h>

/**
 * Alloue une liste de blocs allouables de taille size et renvoie les adresses
 */
int *allocate_allocatable_block_list(int fd, size_t size, BLOCK_TYPE *types);

/**
 * Désalloue une liste de blocs allouables si celle-ci est triée et les adresses valides
 * et si elles le sont, désalloue celles qui sont non libres
 */
int deallocate_allocatable_blocks(int fd, int *block_addrs, size_t size);

/**
 * Alloue un inode un block d'inode si c'est possible
 */
int allocate_inode_block(int fd, const char *name, struct super_block *sp);

/**
 * Désalloue le block d'inode à l'addresse addr si il est valide dans les bitmaps en diminuant le nombre de fichiers
 * alloués en donnant le nom du fichier et le superblock du conteneur
 */
int deallocate_inode_block(int fd, struct inode_block_with_address *inodewa, struct super_block *sp);

#endif // CONTAINER_ALLOCATION_H
