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

struct address_block_data {};

struct address_block {
    struct block_info info;
    int address[ADDRESS_BLOCK_LEN];
};

struct data_block {
    struct block_info info;
    char data[EFFECTIVE_BLOCK_SIZE];
};

struct allocatable_block {
    struct block_info info;
    char data[EFFECTIVE_BLOCK_SIZE];
};

/*
 * Retourne la valeur d'initialisation d'un bloc allouable libre
 */
struct allocatable_block *get_init_free_allocatable_block();
/*
 * Transforme le bloc allouable libre en data
 */
void set_init_data_block(struct allocatable_block *a);
/*
 * Transforme le bloc allouable libre en indirection simple
 */
void set_init_simple_indirection_block(struct allocatable_block *a);
/*
 * Transforme le bloc allouable libre en indirection double
 */
void set_init_double_indirection_block(struct allocatable_block *a);
/*
 * Mise en place d'une adresse à l'indice index
 */
int set_address_at(struct address_block *a, size_t index, int addr);
/*
 * Recherche d'une addresse libre dans le bloc d'addresse
 */
int find_free_address(struct address_block *block);

#endif // ADDRESS_BLOCK_H
