#ifndef CONTAINER_SHA1_H
#define CONTAINER_SHA1_H

#include "../structures/block.h"

#include <pthread.h>

/**
 * Renvoie la liste allouées des threads de longueur nb_threads qui vérifient si la rangée de
 * blocks données en arguments est corrompus
 */
pthread_t *verify_sha1_for_a_bloc_range(const struct block *blcks, size_t nb_blocks, size_t nb_threads);

#endif // CONTAINER_SHA1_H
