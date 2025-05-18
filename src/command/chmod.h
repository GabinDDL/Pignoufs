#ifndef CHMOD_H
#define CHMOD_H

#include "../container/container.h"
#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "command.h"

int chmod_cmd(struct command *c);

#endif