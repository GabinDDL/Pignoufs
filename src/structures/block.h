#ifndef BLOCK_H
#define BLOCK_H

#include "../utils/hash.h"
#include "block_info.h"

struct block_data {
    char data[EFFECTIVE_BLOCK_SIZE];
};

struct block {
    struct block_info info;
    struct block_data data;
};

/**
 * Pour un block, vérifie si son hash dans son block_info correspond à celui calculable par ses datas
 * et affiche un message si un bloc est corrompu et renvois EXIT_FAILURE
 */
int verify_sha1(struct block *blck);

/**
 * Pour un block, update son hash par rapport à ses données
 */
void update_sha1(struct block *blck);

#endif // BLOCK_H
