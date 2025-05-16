#ifndef BLOCK_INFO_H
#define BLOCK_INFO_H

#include <openssl/sha.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EFFECTIVE_BLOCK_SIZE 4000
#define OTHER_DATA_SIZE 4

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
    sem_t file_write_semaphore;
    sem_t file_nb_readers_semaphore;
    uint32_t file_nb_readers;
    struct other_data odata;
};

size_t get_block_size();

#endif // BLOCK_INFO_H
