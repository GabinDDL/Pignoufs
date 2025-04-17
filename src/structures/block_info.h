#ifndef BLOCK_H
#define BLOCK_H

#include <openssl/sha.h>
#include <stdint.h>

#define EFFECTIVE_BLOCK_SIZE 4000
#define OTHER_DATA_SIZE 72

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
    struct other_data odata;
};

size_t get_block_size();

#endif // BLOCK_H
