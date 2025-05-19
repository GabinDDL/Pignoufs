#ifndef INPUT_H
#define INPUT_H

#include "command.h"

#include "../container/container_inode_management.h"
#include "../container/container_write.h"

/**
 * Execute la commande input qui écrit l'entrée standard dans le fichier
 * du système donné en argument
 */
int input_cmd(struct command *command);

#endif // INPUT_H
