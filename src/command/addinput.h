#ifndef ADDINPUT_H
#define ADDINPUT_H

#include "command.h"

#include "../container/container_inode_management.h"
#include "../container/container_write.h"

/**
 * Execute la commande addinput qui ajoute l'entrée standard dans le fichier
 * du système donné en argument
 */
int addinput_cmd(struct command *command);

#endif // ADDINPUT_H
