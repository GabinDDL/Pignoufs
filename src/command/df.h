#ifndef DF_H
#define DF_H

#include "command.h"

#include "../container/container_read.h"

/**
 * Execute la commande df qui donne le nombre de blocs de données si sans argument
 * Sinon pour seul argument, df peut renvoyer
 * - La taille du conteneur si -s donné
 * - Le nombre de blocs si -nbb donné
 * - Le nombre d'inodes si -nbi donné
 * - Le nombre de blocs allouables si -nba donné
 * - Le nombre de fichier si -nbf donné
 * - Le nombre d'octets libres (blocs de données + données de fichiers non utilisées) si -nbd donné
 */
int df_cmd(struct command *command);

#endif // DF_H
