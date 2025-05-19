#ifndef COMMAND_PARSER_H
#define COMMAND_PARSER_H

#include "../command/command.h"

/**
 * Parse une commande donnée en entrée avec son nombre d'arguments et ses arguments et
 * retourne la structure de commande associée
 */
struct command *parse_command(int argc, const char *argv[]);

#endif // COMMAND_PARSER_H
