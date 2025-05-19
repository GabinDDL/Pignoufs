#ifndef LOCK_H
#define LOCK_H

#include "command.h"

#include "../container/container_inode_management.h"

/**
 * Execute la commande lock qui verrouille en lecture si r est donné en
 * argument, ou en écriture si w.
 * En lecture, d'autres lecteurs peuvent aussi lock en lecture pour lire le fichier.
 * En écriture, le lock est exclusif.
 */
int lock_cmd(struct command *command);

#endif // LOCK_H
