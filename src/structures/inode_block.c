#include "inode_block.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct inode_block *get_init_inode_block(uint32_t flags) {
    /* Setting up the first part of the structure: block_info */
    size_t block_size = get_block_size();
    struct inode_block *ib_block = aligned_alloc(block_size, block_size);
    memset(ib_block, 0, block_size);
    ib_block->info.type = INode;

    /* Set up the second part of the structure: inode_block_data
     * with all fields set to 0 */

    ib_block->data.flags = flags;

    /*

    If we take the second declaration, we would have an instantiation of flags such as:

    // Using a right or lock translation function
    int d = translate_right_or_lock(right);
    int v = translate_right_or_lock(lock);

    We can now place all this in flags:
    ib_block -> data.flags = (1 & 0x1) << 5 | (d & 0x3) << 3 | (v & 0x3) << 1 | (rep_or_file & 0x1)
    */
    ib_block->data.size = 0;
    ib_block->data.creation_date = 0;
    ib_block->data.last_access_date = 0;
    ib_block->data.last_modification_date = 0;

    memset(ib_block->data.name, 0, sizeof(ib_block->data.name));
    memset(ib_block->data.addresses, -1, sizeof(ib_block->data.addresses));
    ib_block->data.double_interaction_block_nb = -1;
    memset(ib_block->data.extension, 0, sizeof(ib_block->data.extension));

    get_hash_of(&ib_block->data, EFFECTIVE_BLOCK_SIZE, ib_block->info.hash);

    return ib_block;
}

/*

int translate_right_or_lock(char *c){
    if(strcmp(c, "rw") == 0) return 3;
    else if(strcmp(c, "r") == 0) return 1;
    else if(strcmp(c, "w") == 0) return 2;

    return 0;
}

*/

int inode_block_name(struct inode_block *inode, const char *name) {
    /* Remove the '/' at the beginning of the string */
    while (*name == '/')
        name++;

    if (*name == '\0') {
        perror("Empty file name\n");
        return EXIT_FAILURE;
    }

    size_t size = strlen(name);
    if (size > 255) {
        fprintf(stderr, "Too long inode name\n");
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < size; i++) {
        if (name[i] == '/' || name[i] == '\0') {
            fprintf(stderr, "Invalid name\n");
            return EXIT_FAILURE;
        }
    }

    memcpy(inode->data.name, name, size);
    memset(inode->data.name + size, 0, INODE_NAME_LEN - size);

    return EXIT_SUCCESS;
}
