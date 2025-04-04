#include <openssl/sha.h>
#include <stdint.h>

#ifndef BLOC_H
#define BLOC_H

#define EFFECTIVE_BLOC_SIZE 4000
#define OTHER_DATA_SIZE 72

typedef enum type_bloc {
    SuperBloc = 1,
    BitMap = 2,
    INode = 3,
    AllocableFreeBloc = 4,
    DataBloc = 5,
    SimpleIndirectionBloc = 6,
    DoubleIndirectionBloc = 7
} BLOC_TYPE;

struct other_data {
    uint8_t data[OTHER_DATA_SIZE];
};

struct bloc_info {
    unsigned char hash[SHA_DIGEST_LENGTH];
    uint32_t type;
    struct other_data odata;
};

#endif // BLOC_H
