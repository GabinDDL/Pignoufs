#ifndef CONTAINER_INITIALIZATION_H
#define CONTAINER_INITIALIZATION_H

#include <inttypes.h>

/**
 * Initialise le conteneur dans le fichier régulier à path, avec le nombre d'inodes et de blocs allouables
 */
int init_container(const char *path, int32_t nb_inodes, int32_t nb_allocatable);

#endif // CONTAINER_INITIALIZATION_H
