#ifndef CONTAINER_H
#define CONTAINER_H

#include <stdint.h>

/**
 * Initialize container in regular file at path, with the number of inode and allocable blocks
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocables);

#endif // CONTAINER_H
