#ifndef UNMOUNT_H
#define UNMOUNT_H

#include "command.h"

#include "../container/container_lock.h"

/**
 * Execute la commande unmount qui démonte le conteneur de ses outils de verrouillage pour accès concurrent
 */
int unmount_cmd(struct command *command);

#endif // UNMOUNT_H
