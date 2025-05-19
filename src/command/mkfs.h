#ifndef MKFS_H
#define MKFS_H

#include "command.h"

/**
 * Execute la commande mkfs qui crée un conteneur en lui donnant le nombre d'inodes et de blocs allouables
 */
int mkfs_cmd(const struct command *command);

#endif // MKFS_H
