#ifndef COMMAND_RUNNER_H
#define COMMAND_RUNNER_H

#include "../command/add.h"
#include "../command/addinput.h"
#include "../command/cat.h"
#include "../command/chmod.h"
#include "../command/command.h"
#include "../command/cp.h"
#include "../command/df.h"
#include "../command/fsck.h"
#include "../command/help.h"
#include "../command/input.h"
#include "../command/lock.h"
#include "../command/ls.h"
#include "../command/mkfs.h"
#include "../command/mount.h"
#include "../command/rm.h"
#include "../command/unmount.h"

/**
 * Execute la commande donnée en argument si elle est valide
 */
int run_command(struct command *command);

#endif // COMMAND_RUNNER_H
