#ifndef ADDRESS_BLOC_H
#define ADDRESS_BLOC_H

#include "bloc_info.h"
#include <stdint.h>

#define ADDRESS_BLOC_LEN 1000

struct address_bloc_data {
    int address[ADDRESS_BLOC_LEN];
};

struct address_bloc {
    struct bloc_info info;
    struct address_bloc_data data;
};

#endif // ADDRESS_BLOC_H
