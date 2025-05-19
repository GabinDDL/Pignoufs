#ifndef LS_H
#define LS_H

#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "command.h"

#include "../container/container_inode_management.h"

/*
 * Affichage des fichiers du container
 */
int ls_cmd(struct command *c);

/**
 * Compare le noù de deux inodes afin de faciliter le tri
 */
int compare_str(const void *a, const void *b);

/**
 * Affiche les informations demandés d'une inode
 */
int print_inode(struct inode_block_with_address *i, bool option_l);

#endif
