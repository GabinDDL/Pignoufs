#include "inode_block.h"

struct inode_block *init_free_inode_block() {
    /* Setting up the first part of the structure: block_info */
    size_t block_size = get_block_size();
    struct inode_block *ib_block = aligned_alloc(block_size, block_size);
    memset(ib_block, 0, block_size);
    ib_block->info.type = Inode;

    /* Set up the second part of the structure: inode_block_data
     * with all fields set to 0 */

    ib_block->data.flags = 0;
    ib_block->data.size = 0;
    ib_block->data.creation_date = 0;
    ib_block->data.last_access_date = 0;
    ib_block->data.last_modification_date = 0;

    memset(ib_block->data.name, 0, sizeof(ib_block->data.name));
    memset(ib_block->data.addresses, 0, sizeof(ib_block->data.addresses));
    ib_block->data.double_interaction_block_nb = 0;
    memset(ib_block->data.extension, 0, sizeof(ib_block->data.extension));

    get_hash_of(&ib_block->data, EFFECTIVE_BLOCK_SIZE, ib_block->info.hash);

    return ib_block;
}

void set_init_inode_block(struct inode_block *i, char *right, char *lock, uint32_t date, int rep_or_file) {
    int d = translate_right_or_lock(right);
    int v = translate_right_or_lock(lock);

    i->data.flags = (1 & 0x1) << 5 | (d & 0x3) << 3 | (v & 0x3) << 1 | (rep_or_file & 0x1);
    i->data.creation_date = date;
    memset(i->data.addresses, -1, sizeof(i->data.addresses));
    i->data.double_interaction_block_nb = -1;
}

int translate_right_or_lock(char *c) {
    if (strcmp(c, "rw") == 0)
        return 3;
    else if (strcmp(c, "r") == 0)
        return 1;
    else if (strcmp(c, "w") == 0)
        return 2;

    return 0;
}

int set_last_access_date_inode_block(struct inode_block *i) {
    time_t new_last_access_date = time(NULL);
    if (new_last_access_date == (time_t)-1) {
        perror("Error when trying to set the last access date of an inode !\n");
        return EXIT_FAILURE;
    }

    i->data.last_access_date = (uint32_t)new_last_access_date;
    return EXIT_SUCCESS;
}

int set_last_modification_date_inode_block(struct inode_block *i) {
    time_t new_last_modification_date = time(NULL);
    if (new_last_modification_date == (time_t)-1) {
        perror("Error when trying to set the last access date of an inode !\n");
        return EXIT_FAILURE;
    }

    i->data.last_modification_date = (uint32_t)new_last_modification_date;
    return EXIT_SUCCESS;
}

int change_name_file(struct inode_block *inode, const char *name) {
    int tmp = 0;
    /* Remove the '/' at the beginning of the string */
    while (*name == '/')
        tmp++;

    if (tmp != 2) {
        perror("No conform name !\n");
        return EXIT_FAILURE;
    }

    name += 2;

    if (*name == '\0') {
        perror("Empty file name !\n");
        return EXIT_FAILURE;
    }

    size_t size = strlen(name);
    if (size > INODE_NAME_LEN - 1) {
        fprintf(stderr, "Too long inode name!\n");
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < size; i++) {
        if (name[i] == '/' || name[i] == '\0') {
            fprintf(stderr, "Invalid name!\n");
            return EXIT_FAILURE;
        }
    }

    memcpy(inode->data.name, name, size);
    memset(inode->data.name + size, 0, INODE_NAME_LEN - size);

    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);

    return EXIT_SUCCESS;
}
