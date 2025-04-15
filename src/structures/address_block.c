#include "address_block.h"

struct address_block *get_init_free_address_block() {
    /* Setting up the first part of the structure: block_info */
    size_t block_size = get_block_size();
    struct address_block *addr_block = aligned_alloc(block_size, block_size);
    memset(addr_block, 0, block_size);
    addr_block->info.type = AllocableFree;

    /* Set up the second part of the structure: address_block_data
     * with all fields set to 0 */
    memset(addr_block->data.address, -1, sizeof(addr_block->data.address));

    return addr_block;
}

int set_init_data_block(struct address_block *a) {
    a->info.type = Data;
    return EXIT_SUCCESS;
}

int set_init_simple_indirection_bloc(struct address_block *a) {
    a->info.type = SimpleIndirection;

    return EXIT_SUCCESS;
}

int set_init_double_indirection_bloc(struct address_block *a) {
    a->info.type = DoubleIndirection;

    return EXIT_SUCCESS;
}

bool set_address_at(struct address_block *a, size_t index, int addr) {
    if (index >= ADDRESS_BLOCK_LEN)
        return false;

    a->data.address[index] = addr;
    return true;
}

int find_free_address(struct address_block *block) {
    for (int i = 0; i < ADDRESS_BLOCK_LEN; i++) {
        if (block->data.address[i] == -1)
            return i;
    }

    return EXIT_FAILURE;
}