#include "inode_block.h"

struct inode_block *get_init_free_inode_block() {
    /* Setting up the first part of the structure: block_info */
    size_t block_size = get_block_size();
    struct inode_block *ib_block = aligned_alloc(block_size, block_size);
    memset(ib_block, 0, block_size);
    ib_block->info.type = INode;

    /* Set up the second part of the structure: inode_block_data
     * with all fields set to 0 */
    get_hash_of(&ib_block->data, EFFECTIVE_BLOCK_SIZE, ib_block->info.hash);

    return ib_block;
}

int set_init_file_inode_block(struct inode_block *i, uint32_t flags, const char *name) {
    i->data.flags = flags;

    time_t t = time(NULL);
    if (t == (time_t)-1) {
        perror("Error when trying to set the creation date !\n");
        return EXIT_FAILURE;
    }

    i->data.creation_date = (uint32_t)t;

    change_name_file(i, name);

    memset(i->data.addresses, -1, sizeof(i->data.addresses));
    i->data.double_interaction_block_nb = -1;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}

uint32_t set_flags(int right_read, int right_write, int lock_read, int lock_write, int rep_or_file) {
    int d = 0;
    int l = 0;
    if (right_read && right_write)
        d = 3;
    else if (right_read)
        d = 1;
    else if (right_write)
        d = 2;

    if (lock_read && lock_write)
        l = 3;
    else if (lock_read)
        l = 1;
    else if (lock_write)
        l = 2;

    uint32_t res = (1 & 0x1) << 5 | (d & 0x3) << 3 | (l & 0x3) << 1 | (rep_or_file & 0x1);
    return res;
}

int set_last_access_date_inode_block(struct inode_block *i) {
    time_t new_last_access_date = time(NULL);
    if (new_last_access_date == (time_t)-1) {
        perror("Error when trying to set the last access date of an inode !\n");
        return EXIT_FAILURE;
    }

    i->data.last_access_date = (uint32_t)new_last_access_date;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}

int set_last_modification_date_inode_block(struct inode_block *i) {
    time_t new_last_modification_date = time(NULL);
    if (new_last_modification_date == (time_t)-1) {
        perror("Error when trying to set the last access date of an inode !\n");
        return EXIT_FAILURE;
    }

    i->data.last_modification_date = (uint32_t)new_last_modification_date;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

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
        // verifier la presence des '/' selon si rep ou fichier ***
        if (name[i] == '\0') {
            fprintf(stderr, "Invalid name!\n");
            return EXIT_FAILURE;
        }
    }

    memcpy(inode->data.name, name, size);
    memset(inode->data.name + size, 0, INODE_NAME_LEN - size);
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);

    return EXIT_SUCCESS;
}

int set_rights_inode_block(struct inode_block *i, uint32_t flags) {
    if (flags < 0) {
        perror("Given flags non valide !\n");
        return EXIT_FAILURE;
    }
    i->data.flags = flags;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}