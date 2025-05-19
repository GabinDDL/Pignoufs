#include "container_sha1.h"

/**
 * Fonction de thread qui pour une rangée vérifie si des blocs sont corrompus
 */
void *verify_sha1_range(void *arg) {
    struct block_range_thread_arg *thread_arg = arg;

    for (size_t i = thread_arg->start; i < thread_arg->end; i++) { // On parcourt la rangée de blocs
        if (verify_sha1(&(thread_arg->blocks[i])) != EXIT_SUCCESS) // On vérifie le SHA1 pour le bloc de la rangée
        {
            free(arg);
            pthread_exit((void *)EXIT_FAILURE);
        }
    }
    free(arg);
    pthread_exit((void *)EXIT_SUCCESS);
}

void *update_sha1_range(void *arg) {
    struct block_range_thread_arg *thread_arg = arg;

    for (size_t i = thread_arg->start; i < thread_arg->end; i++) { // On parcourt la rangée de blocs
        update_sha1(&(thread_arg->blocks[i]));                     // On vérifie le SHA1 pour le bloc de la rangée
    }
    free(arg);
    pthread_exit((void *)EXIT_SUCCESS);
}

pthread_t *verify_sha1_for_a_bloc_range(struct block *blcks, size_t nb_blocks, size_t nb_threads) {
    pthread_t *threads = malloc(sizeof(pthread_t) * nb_threads); // Threads à renvoyer pour attendre à la fin
    size_t nb_blocks_for_thread = nb_blocks / nb_threads;        // Blocs par threads
    size_t remainder = nb_blocks % nb_threads;                   // Blocs restants

    for (int i = 0; i < nb_threads; i++) {
        // On initialise les variables de rangées
        struct block_range_thread_arg *arg;
        arg = malloc(sizeof(struct block_range_thread_arg));
        arg->blocks = blcks;
        arg->start = i * nb_blocks_for_thread;
        arg->end = arg->start + nb_blocks_for_thread;
        if (i == NB_THREAD_CAN_USE - 1) { // Si c'est le dernier, on vérifie les blocs restants
            arg->end += remainder;
        }
        if (pthread_create(&threads[i], NULL, verify_sha1_range, arg) != 0) {
            free(threads);
            return NULL;
        }
    }
    return threads;
}

/**
 * Renvoie la liste allouées des threads de longueur nb_threads qui actualise les sha1 de la rangée de
 * blocks données en arguments
 */
pthread_t *update_sha1_for_a_bloc_range(struct block *blcks, size_t nb_blocks, size_t nb_threads) {
    pthread_t *threads = malloc(sizeof(pthread_t) * nb_threads); // Threads à renvoyer pour attendre à la fin
    size_t nb_blocks_for_thread = nb_blocks / nb_threads;        // Blocs par threads
    size_t remainder = nb_blocks % nb_threads;                   // Blocs restants

    for (int i = 0; i < nb_threads; i++) {
        // On initialise les variables de rangées
        struct block_range_thread_arg *arg;
        arg = malloc(sizeof(struct block_range_thread_arg));
        arg->blocks = blcks;
        arg->start = i * nb_blocks_for_thread;
        arg->end = arg->start + nb_blocks_for_thread;
        if (i == NB_THREAD_CAN_USE - 1) { // Si c'est le dernier, on vérifie les blocs restants
            arg->end += remainder;
        }
        if (pthread_create(&threads[i], NULL, verify_sha1_range, arg) != 0) {
            free(threads);
            return NULL;
        }
    }
    return threads;
}

