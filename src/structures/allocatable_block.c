#include "allocatable_block.h"

#include "../utils/hash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct allocatable_block *get_init_free_allocatable_block() {
    /* Mise en place de la structure */
    size_t block_size = get_block_size();
    struct allocatable_block *all_block = aligned_alloc(block_size, block_size);
    memset(all_block, 0, block_size);
    all_block->info.type = AllocatableFree;

    get_hash_of(&all_block->data, EFFECTIVE_BLOCK_SIZE, all_block->info.hash);

    return all_block;
}

int set_dealloc_allocatable_block(struct allocatable_block *a) {
    a->info.type = AllocatableFree;
    return EXIT_SUCCESS;
}

void set_init_data_block(struct allocatable_block *a) {
    a->info.type = Data;
    memset(a->data, 0, sizeof(a->data));
    get_hash_of(&a->data, EFFECTIVE_BLOCK_SIZE, a->info.hash);
}

void set_init_simple_indirection_block(struct allocatable_block *a) {
    a->info.type = SimpleIndirection;
    memset(a->data, -1, sizeof(a->data));
    get_hash_of(&a->data, EFFECTIVE_BLOCK_SIZE, a->info.hash);
}

void set_init_double_indirection_block(struct allocatable_block *a) {
    a->info.type = DoubleIndirection;
    memset(a->data, -1, sizeof(a->data));
    get_hash_of(&a->data, EFFECTIVE_BLOCK_SIZE, a->info.hash);
}

int set_init_allocatable_block(struct allocatable_block *a, BLOCK_TYPE block_type) {
    switch (block_type) {
        case Data:
            set_init_data_block(a);
            return EXIT_SUCCESS;
        case SimpleIndirection:
            set_init_simple_indirection_block(a);
            return EXIT_SUCCESS;
        case DoubleIndirection:
            set_init_double_indirection_block(a);
            return EXIT_SUCCESS;
        default:
            return EXIT_FAILURE;
    }
}

int set_address_at(struct address_block *a, size_t index, int addr) {
    if (index >= ADDRESS_BLOCK_LEN)
        return EXIT_FAILURE;

    a->address[index] = addr;
    get_hash_of(&a->address, EFFECTIVE_BLOCK_SIZE, a->info.hash);
    return EXIT_SUCCESS;
}

int find_free_address(const struct address_block *block) {
    for (int i = 0; i < ADDRESS_BLOCK_LEN; i++) {
        if (block->address[i] == -1)
            return i;
    }

    return -1;
}

int write_data_into_data_block(struct data_block *block, const char *data, size_t size) {
    if (size > EFFECTIVE_BLOCK_SIZE) {
        fprintf(stderr, "Cannot write more than a block can contain.\n");
        return EXIT_FAILURE;
    }
    memcpy(block->data, data, size * sizeof(char));
    get_hash_of(block->data, EFFECTIVE_BLOCK_SIZE, block->info.hash);
    return EXIT_FAILURE;
}

int add_data_into_data_block(struct data_block *block, const char *data, size_t deb, size_t size) {
    if (deb >= EFFECTIVE_BLOCK_SIZE || deb + size > EFFECTIVE_BLOCK_SIZE) {
        fprintf(stderr, "Cannot write more than a block can contain.\n");
        return EXIT_FAILURE;
    }
    memcpy(block->data + deb, data, size * sizeof(char));
    get_hash_of(block->data, EFFECTIVE_BLOCK_SIZE, block->info.hash);
    return EXIT_FAILURE;
}
