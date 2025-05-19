#ifndef CONTAINER_UTILS_H
#define CONTAINER_UTILS_H

#include <stdbool.h>
#include <stdlib.h>

#define NB_THREAD_CAN_USE 4

/**
 * Arguments de threads qui représente une rangée de blocs
 */
struct block_range_thread_arg {
    const struct block *blocks;
    size_t start;
    size_t end;
};

/**
 * Retourne le nombre de bitmaps à l'intérieur du système de fichier avec nb_blocks blocs
 */
int32_t get_nb_bitmaps(int32_t nb_blocks);

/**
 * Retourne le nombre de blocs considérant le nombre d'inodes et de blocs allouables pour calculer
 * le nombre totals de blocs avec en plus le superblock et les bitmaps
 */
int32_t get_nb_blocks(int32_t nb_inodes, int32_t nb_allocatable);

/**
 * Renvoie le descripteur du conteneur ouvert en lecture
 */
int open_container_to_read(const char *path);

/**
 * Renvoie le descripteur du conteneur ouvert en lecture et en écriture
 */
int open_container_to_read_write(const char *path);

/**
 * Cleanup les threads de vérification en attendant leur terminaison avant
 */
void cleanup_threads(pthread_t *threads, unsigned nb);

/**
 * Get prot depending of to_read
 */
int get_prot_for_read_write(bool to_read);

#endif // CONTAINER_UTILS_H
