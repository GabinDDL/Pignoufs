#ifndef ADDRESS_BLOCK_H
#define ADDRESS_BLOCK_H

#include "../utils/hash.h"
#include "block_info.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ADDRESS_BLOCK_LEN 1000

struct address_block_data {
    int address[ADDRESS_BLOCK_LEN];
};

struct address_block {
    struct block_info info;
    struct address_block_data data;
};

/*
 * Retourne la valeur d'initialisation d'un bloc d'address libre
 */
struct address_block *get_init_free_allocated_block();
/*
 * Transforme le bloc d'allocation libre en data
 */
void set_init_data_block(struct address_block *a);
/*
 * Transforme le bloc d'allocation libre en allocation simple
 */
void set_init_simple_indirection_bloc(struct address_block *a);
/*
 * Transforme le bloc d'allocation libre en allocation double
 */
void set_init_double_indirection_bloc(struct address_block *a);
/*
 * Mise en place d'une adresse à l'indice index
 */
bool set_address_at(struct address_block *a, size_t index, int addr);
/*
 * Recherche d'une addresse libre dans le bloc d'addresse
 */
int find_free_address(struct address_block *block);

#endif // ADDRESS_BLOCK_H
