#include "address_block.h"

struct address_block *get_init_free_allocated_block() {
    /* Mise en place de la première partie de la structure: block_info */
    size_t block_size = get_block_size();
    struct address_block *addr_block = aligned_alloc(block_size, block_size);
    memset(addr_block, 0, block_size);
    addr_block->info.type = AllocableFree;

    /* Mise en place de la deuxième partie de la structure : address_block_data
     * avec tout les champs à 0 */
    memset(addr_block->data.address, 0, sizeof(addr_block->data.address));
    get_hash_of(&addr_block->data, EFFECTIVE_BLOCK_SIZE, addr_block->info.hash);

    return addr_block;
}

void set_init_data_block(struct address_block *a) {
    a->info.type = Data;
    memset(a->data.address, -1, sizeof(a->data.address));
    get_hash_of(&a->data, EFFECTIVE_BLOCK_SIZE, a->info.hash);
}

void set_init_simple_indirection_bloc(struct address_block *a) {
    a->info.type = SimpleIndirection;
    memset(a->data.address, -1, sizeof(a->data.address));
    get_hash_of(&a->data, EFFECTIVE_BLOCK_SIZE, a->info.hash);
}

void set_init_double_indirection_bloc(struct address_block *a) {
    a->info.type = DoubleIndirection;
    memset(a->data.address, -1, sizeof(a->data.address));
    get_hash_of(&a->data, EFFECTIVE_BLOCK_SIZE, a->info.hash);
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

    return -1;
}