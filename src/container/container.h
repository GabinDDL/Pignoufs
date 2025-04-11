#ifndef CONTAINER_H
#define CONTAINER_H

#include <stdint.h>

/**
 * Initialise le conteneur d'un fichier régulier considérant un chemin, le nombre d'inodes et blocs allouables voulu du
 * conteneur
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocables);

#endif // CONTAINER_H
