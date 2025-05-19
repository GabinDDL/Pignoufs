#ifndef CP_H
#define CP_H

#include "command.h"

#include "../container/container_inode_management.h"
#include "../container/container_write.h"

/**
 * Execute la commande cp qui copie les données du 1er argument dans le 2ème
 * à condition qu'ils soient valide et que l'un des deux soit du système pignoufs
 */
int cp_cmd(struct command *command);

#endif // CP_H
