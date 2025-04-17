#ifndef BLOCK_INFO_H
#define BLOCK_INFO_H

#include <openssl/sha.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EFFECTIVE_BLOCK_SIZE 4000
#define OTHER_DATA_SIZE 40

typedef enum type_block {
    Super = 1,
    BitMap = 2,
    INode = 3,
    AllocatableFree = 4,
    Data = 5,
    SimpleIndirection = 6,
    DoubleIndirection = 7
} BLOCK_TYPE;

struct other_data {
    uint8_t data[OTHER_DATA_SIZE];
};

struct block_info {
    unsigned char hash[SHA_DIGEST_LENGTH];
    uint32_t type;
    sem_t lock_semaphore;
    struct other_data odata;
};

size_t get_block_size();

/**
 * Initialise le sémaphore de verrouillage de bloc
 */
int init_lock_semaphore(struct block_info *block_info);


/**
 * Détruit le sémaphore de verrouillage de bloc
 */
int destroy_lock_semaphore(struct block_info *block_info);

#endif // BLOCK_INFO_H
