#ifndef CAT_H
#define CAT_H

#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "command.h"

#include "../container/container_inode_management.h"
#include "../container/container_read.h"

int cat_cmd(struct command *c);

#endif
