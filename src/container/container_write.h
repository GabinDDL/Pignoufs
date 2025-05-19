#ifndef CONTAINER_WRITE_H
#define CONTAINER_WRITE_H

#include "container_block_management.h"

#include <sys/stat.h>

/**
 * Ecrit toutes les données du fichier donné en argument si il est valide dans l'inode
 * si c'est possible
 */
int write_data_file_into_inode(int fd, const char *fic, struct inode_block *inode);

/**
 * Ecrit toutes les données de l'inode donnée en argument dans le fichier si il est
 * valide
 */
int write_data_inode_into_file(int fd, const char *fic, struct inode_block *inode);

/**
 * Ecrit toutes les données de l'inode donnée en argument dans l'autre inode donnée en argument
 */
int write_data_inode_into_inode(int fd, struct inode_block *to_read, struct inode_block *to_write);

/**
 * Ecrit les données de l'entrée standard dans l'inode donnée en argument, avec la possibilité d'overwrite
 */
int write_input_into_inode(int fd, struct inode_block *inode, bool overwrite);

/**
 * Ajoute toutes les données du fichier donné en argument si il est valide dans l'inode
 * si c'est possible
 */
int add_data_file_into_inode(int fd, const char *fic, struct inode_block *inode);

#endif // CONTAINER_WRITE_H
