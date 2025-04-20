#ifndef MOUNT_H
#define MOUNT_H

#include "../container/container.h"
#include "command.h"

/**
 * Execute la commande mount qui monte le conteneur ses outils de verrouillage pour accès concurrent
 */
int mount_cmd(struct command *command);

#endif // MOUNT_H
