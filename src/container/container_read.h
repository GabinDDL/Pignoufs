#ifndef CONTAINER_READ_H
#define CONTAINER_READ_H

#include "container_block_management.h"

/**
 * Affichage de toutes les données de l'inode donnée en argument
 */
int print_inode_block(int fd, struct inode_block *inode);

/**
 * Cleanup le superblock donné en argument en l'unlockant en même temps
 */
void cleanup_super_block(int fd, struct super_block *sp);

/**
 * Donne le nombre d'octets de données libres :
 * - Le nombre d'octets des blocs de données libres
 * - Le nombre d'octets non utilisés des blocs de données d'inodes
 */
ssize_t get_nb_free_byte_of_container(int fd);

#endif // CONTAINER_READ_H
