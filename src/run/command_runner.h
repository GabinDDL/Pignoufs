#ifndef COMMAND_RUNNER_H
#define COMMAND_RUNNER_H

#include "../command/command.h"
#include "../command/help.h"
#include "../command/mkfs.h"

/**
 * Execute la commande donnée en argument si elle est valide
 */
int run_command(struct command *command);

#endif // COMMAND_RUNNER_H
