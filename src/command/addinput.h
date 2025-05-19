#ifndef ADDINPUT_H
#define ADDINPUT_H

#include "command.h"

/**
 * Execute la commande addinput qui ajoute l'entrée standard dans le fichier
 * du système donné en argument
 */
int addinput_cmd(const struct command *command);

#endif // ADDINPUT_H
