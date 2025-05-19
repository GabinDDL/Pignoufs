#ifndef FSCK_H
#define FSCK_H

#include "command.h"

#include "../container/container_verification.h"

/**
 * Execute la commande fsck qui démonte le conteneur et qui procède à plusieurs vérifications :
 * - Le magic number du super bloc
 * - Si le conteneur a la bonne taille par rapport aux blocs du super bloc
 * - Si le super bloc a des valeurs cohérentes
 * - Si les types de tout les blocs sont cohérents avec les informations du super bloc et dans le bon ordre
 * - Si les blocs (inode ou allouable) sont alloués dans les bitmap quand alloués, et inversement et le super bloc et
 * bitmap alloués
 * - Si tout les blocs ont le bon hash par rapport à leur données
 */
int fsck_cmd(struct command *command);

#endif // FSCK_H
