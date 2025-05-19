#ifndef CONTAINER_READ_H
#define CONTAINER_READ_H

#include <stdlib.h>

#include "../structures/inode_block.h"
#include "../structures/super_block.h"

/**
 * Affichage de toutes les données de l'inode donnée en argument
 */
int print_inode_block(int fd, const struct inode_block *inode);

/**
 * Donne le nombre d'octets de données libres :
 * - Le nombre d'octets des blocs de données libres
 * - Le nombre d'octets non utilisés des blocs de données d'inodes
 */
ssize_t get_nb_free_byte_of_container(int fd);

#endif // CONTAINER_READ_H
