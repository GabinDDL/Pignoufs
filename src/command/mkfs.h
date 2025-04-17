#ifndef MKFS_H
#define MKFS_H

#include "../container/container.h"
#include "../utils/int_utils.h"
#include "command.h"

/**
 * Execute la commande mkfs qui crée un conteneur en lui donnant le nombre d'inodes et de blocs allouables
 */
int mkfs_cmd(struct command *command);

#endif // MKFS_H
