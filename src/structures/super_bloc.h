#ifndef SUPER_BLOC_H
#define SUPER_BLOC_H

#include "bloc_info.h"
#include <stdint.h>

#define MAGIC_NUMBER_SIZE 8
#define SUPER_BLOC_ZERO 3972

struct super_bloc_data {
    char magic[MAGIC_NUMBER_SIZE];
    int32_t nb_b;
    int32_t nb_i;
    int32_t nb_a;
    int32_t nb_l;
    int32_t nb_f;
    char zero[SUPER_BLOC_ZERO];
};

struct super_bloc {
    struct bloc_info info;
    struct super_bloc_data data;
};

#endif // SUPER_BLOC_H
