#ifndef CHMOD_H
#define CHMOD_H

#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "command.h"

#include "../container/container_inode_management.h"

int chmod_cmd(struct command *c);

#endif
