#ifndef ADD_H
#define ADD_H

#include "command.h"

/**
 * Execute la commande add qui ajoute le contenu du fichier régulier
 * donné en argument dans le fichier du système donné aussi en argument
 */
int add_cmd(const struct command *command);

#endif // ADD_H
