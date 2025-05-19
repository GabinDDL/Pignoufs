#include "inode_block.h"

#include "../utils/hash.h"
#include "../utils/int_utils.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct inode_block *get_init_free_inode_block() {
    /* Mise en place de la première partie de la structure : block_info */
    size_t block_size = get_block_size();
    struct inode_block *ib_block = aligned_alloc(block_size, block_size);
    memset(ib_block, 0, block_size);
    ib_block->info.type = INode;

    /* Mise en place de la deuxième partie de la structure : inode_block_data
     * avec tout les champs à 0 */
    get_hash_of(&ib_block->data, EFFECTIVE_BLOCK_SIZE, ib_block->info.hash);

    return ib_block;
}

int set_dealloc_file_inode_block(struct inode_block *i) {
    // On laisse en place l'extension pour gérer la concurrence et ne pas avoir à remonter le block
    memset(&i->data.flags, 0, sizeof(i->data.flags));
    memset(&i->data.size, 0, sizeof(i->data.size));
    memset(&i->data.creation_date, 0, sizeof(i->data.creation_date));
    memset(&i->data.last_access_date, 0, sizeof(i->data.last_access_date));
    memset(&i->data.last_modification_date, 0, sizeof(i->data.last_modification_date));
    memset(&i->data.name, 0, sizeof(i->data.name));
    memset(&i->data.addresses, 0, sizeof(i->data.addresses));
    memset(&i->data.double_interaction_block_nb, 0, sizeof(i->data.double_interaction_block_nb));
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}

int set_init_file_inode_block(struct inode_block *i, uint32_t flags, const char *name) {
    if (change_name_file(i, name) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
    i->data.flags = flags;

    time_t t = time(NULL);

    i->data.creation_date = (uint32_t)t;
    i->data.last_access_date = (uint32_t)t;
    i->data.last_modification_date = (uint32_t)t;

    memset(i->data.addresses, -1, sizeof(i->data.addresses));
    i->data.double_interaction_block_nb = -1;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}

uint32_t get_flags(bool right_read, bool right_write, bool lock_read, bool lock_write, bool is_file) {
    int d = 0;
    int l = 0;
    int f = 0;
    if (right_read && right_write)
        d = 3;
    else if (right_write)
        d = 1;
    else if (right_read)
        d = 2;

    if (lock_read && lock_write)
        l = 3;
    else if (lock_write)
        l = 1;
    else if (lock_read)
        l = 2;

    if (!is_file) {
        is_file = 1;
    }

    uint32_t res = (1U << (CHAR_BIT - 1)) | (d << (CHAR_BIT - 3)) | (l << (CHAR_BIT - 5)) | (f << (CHAR_BIT - 6));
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
        perror("Error when trying to set the last modification date of an inode !\n");
        return EXIT_FAILURE;
    }

    i->data.last_modification_date = (uint32_t)new_last_modification_date;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}

bool is_system_name_file(const char *name) {
    size_t name_length = strlen(name);
    if (name_length <= 2 || name_length - 2 > INODE_NAME_LEN - 1) {
        return false;
    }
    if (name[0] != '/' || name[1] != '/') {
        return false;
    }
    return true;
}

int change_name_file(struct inode_block *inode, const char *name) {
    if (!is_system_name_file(name)) {
        fprintf(stderr, "Name of file given is not a system name file.\n");
        return EXIT_FAILURE;
    }
    name = name + 2;
    size_t size = strlen(name);

    for (size_t i = 0; i < size; i++) {
        // verifier la presence des '/' selon si rep ou fichier ***
        if (name[i] == '/') {
            fprintf(stderr, "TODO Repository!\n");
            return EXIT_FAILURE;
        }
    }
    memcpy(inode->data.name, name, size + 1);
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);

    return EXIT_SUCCESS;
}

int set_flags_inode_block(struct inode_block *i, uint32_t flags) {
    int nbbit_in_int = 32;
    int mask = 1 << (nbbit_in_int - 6);
    if ((flags & mask) != (i->data.flags & mask)) {
        perror("Flags given are invalid: inode format has been changed\n");
        return EXIT_FAILURE;
    }
    i->data.flags = flags;
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);

    return EXIT_SUCCESS;
}

int init_write_semaphore(struct inode_block *i) {
    if (sem_init(&i->info.file_nb_readers_semaphore, 1, 1) < 0) {
        perror("Error while initialising nb readers semaphore");
        return EXIT_FAILURE;
    }
    if (sem_init(&i->info.file_write_semaphore, 1, 1) < 0) {
        perror("Error while initialising write semaphore");
        return EXIT_FAILURE;
    }
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);
    return EXIT_SUCCESS;
}

int destroy_write_semaphore(struct inode_block *i) {
    if (sem_destroy(&i->info.file_write_semaphore) < 0) {
        perror("Error while closing write lock semaphore");
        return EXIT_FAILURE;
    }

    if (sem_destroy(&i->info.file_nb_readers_semaphore) < 0) {
        perror("Error while closing nb readers lock semaphore");
        return EXIT_FAILURE;
    }
    memset(&i->info.file_write_semaphore, 0, sizeof(sem_t));
    memset(&i->info.file_nb_readers_semaphore, 0, sizeof(sem_t));
    i->info.file_nb_readers = 0;

    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);
    return EXIT_SUCCESS;
}

void wait_read(struct inode_block *i) {
    sem_wait(&i->info.file_nb_readers_semaphore);
    i->info.file_nb_readers++;
    if (i->info.file_nb_readers == 1) {
        sem_wait(&i->info.file_write_semaphore);
    }
    sem_post(&i->info.file_nb_readers_semaphore);
}

void signal_read(struct inode_block *i) {
    sem_wait(&i->info.file_nb_readers_semaphore);
    i->info.file_nb_readers--;
    if (i->info.file_nb_readers == 0) {
        sem_post(&i->info.file_write_semaphore);
    }
    sem_post(&i->info.file_nb_readers_semaphore);
}

void wait_write(struct inode_block *i) {
    sem_wait(&i->info.file_write_semaphore);
}

void signal_write(struct inode_block *i) {
    sem_post(&i->info.file_write_semaphore);
}

void change_lock_to_read(struct inode_block *i, bool to_lock) {
    if (to_lock) {
        i->data.flags = i->data.flags | (1U << (CHAR_BIT - 4));
    } else {
        i->data.flags = i->data.flags & (~(1U << (CHAR_BIT - 4)));
    }
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);
}

void change_lock_to_write(struct inode_block *i, bool to_lock) {
    if (to_lock) {
        i->data.flags = i->data.flags | (1U << (CHAR_BIT - 5));
    } else {
        i->data.flags = i->data.flags & (~(1U << (CHAR_BIT - 5)));
    }
    get_hash_of(&i->data, EFFECTIVE_BLOCK_SIZE, i->info.hash);
}

bool is_existing_file(const struct inode_block *i) {
    return (1U << (CHAR_BIT - 1) & (i->data.flags)) > 0;
}

bool have_right_to_read(const struct inode_block *i) {
    return ((1U << (CHAR_BIT - 2)) & (i->data.flags)) > 0;
}

bool have_right_to_write(const struct inode_block *i) {
    return ((1U << (CHAR_BIT - 3)) & (i->data.flags)) > 0;
}

bool is_same_name_file(const struct inode_block *i, const char *name) {
    unsigned tmp = 0;
    for (unsigned i = 0; i < MIN(strlen(name), 2); i++) {
        if (*name != '/') {
            return false;
        }
        name++;
        tmp++;
    }
    if (tmp != 2) {
        return false;
    }
    return strcmp(name, i->data.name) == 0;
}

bool get_lock_read(const struct inode_block *inode) {
    int read = (inode->data.flags >> (CHAR_BIT - 5)) & 0x03;
    return (read == 3) || (read == 2);
}

bool get_lock_write(const struct inode_block *inode) {
    int write = (inode->data.flags >> (CHAR_BIT - 5)) & 0x03;
    return (write == 3) || (write == 1);
}

bool get_rights_read(const struct inode_block *inode) {
    int read = (inode->data.flags >> (CHAR_BIT - 3)) & 0x03;
    return (read == 3) || (read == 2);
}

bool get_rights_write(const struct inode_block *inode) {
    int write = (inode->data.flags >> (CHAR_BIT - 3)) & 0x03;
    return (write == 3) || (write == 1);
}
