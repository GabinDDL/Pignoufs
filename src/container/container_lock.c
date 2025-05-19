#include "container_lock.h"

#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"
#include "container_sha1.h"
#include "container_utils.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

int lock_block_range(int fd, bool is_read, size_t place, size_t size) {
    size_t block_size = get_block_size();
    struct flock fl;
    if (is_read) {
        fl.l_type = F_RDLCK;
    } else {
        fl.l_type = F_WRLCK;
    }
    fl.l_whence = SEEK_SET;
    fl.l_start = place * block_size;
    fl.l_len = block_size * size;
    fl.l_pid = getpid();

    if (fcntl(fd, F_SETLKW, &fl) < 0) {
        perror("Error when locking block range");
        close(fd);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int unlock_block_range(int fd, size_t place, size_t size) {
    size_t block_size = get_block_size();
    struct flock fl;
    fl.l_type = F_UNLCK;
    fl.l_whence = SEEK_SET;
    fl.l_start = place * block_size;
    fl.l_len = block_size * size;
    fl.l_pid = getpid();

    if (fcntl(fd, F_SETLK, &fl) < 0) {
        perror("Error when unlocking block range");
        close(fd);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * Fonction de thread pour initialiser les sémaphores d'écriture pour une rangée de blocs
 */
static void *init_blocks_lock_semaphore_range(void *arg) {
    struct block_range_thread_arg *thread_arg = arg;

    for (size_t i = thread_arg->start; i < thread_arg->end; i++) { // On parcourt la rangée de blocs
        if (init_write_semaphore((struct inode_block *)&(thread_arg->blocks[i])) ==
            EXIT_FAILURE) { // Initialise le sémaphore du bloc i
            fprintf(stderr, "Error to initialize write semaphore for block %ld\n", i);
            pthread_exit((void *)EXIT_FAILURE);
        }
    }

    pthread_exit((void *)EXIT_SUCCESS);
}

/**
 * Fonction de thread pour détruire les sémaphores d'écriture pour une rangée de blocs
 */
static void *destroy_blocks_lock_semaphore_range(void *arg) {
    struct block_range_thread_arg *thread_arg = arg;

    for (size_t i = thread_arg->start; i < thread_arg->end; i++) { // On parcourt la rangée de blocs
        if (destroy_write_semaphore((struct inode_block *)&(thread_arg->blocks[i])) ==
            EXIT_FAILURE) { // Détruit le sémaphore du bloc i
            fprintf(stderr, "Error to destroy write semaphore for block %ld\n", i);
            pthread_exit((void *)EXIT_FAILURE);
        }
    }

    pthread_exit((void *)EXIT_SUCCESS);
}

/**
 * Gère l'initialisation ou la destruction en fonction de init des sémaphores d'inodes du conteneur
 * à une certaine place et à un certain nombre
 */
static int manage_blocks_lock_semaphores(int fd, size_t place, int32_t nb_blocks, bool init) {
    size_t block_size = get_block_size();
    struct block *blcks =
        mmap(NULL, block_size * nb_blocks, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
             place * block_size); // On projette pour initialiser les sémaphores pour les inodes du conteneur

    if (blcks == MAP_FAILED) {
        fprintf(stderr, "Error while projecting %d descriptor to init lock semaphores.\n", fd);
        return EXIT_FAILURE;
    }
    lock_block_range(fd, false, place, nb_blocks);

    pthread_t threads[NB_THREAD_CAN_USE];

    struct block_range_thread_arg args[NB_THREAD_CAN_USE];

    size_t nb_blocks_for_thread = nb_blocks / NB_THREAD_CAN_USE; // Blocs par threads
    size_t remainder = nb_blocks % NB_THREAD_CAN_USE;            // Blocs restants

    for (int i = 0; i < NB_THREAD_CAN_USE; i++) {
        // On initialise les variables de rangées
        args[i].blocks = blcks;
        args[i].start = i * nb_blocks_for_thread;
        args[i].end = args[i].start + nb_blocks_for_thread;
        if (i == NB_THREAD_CAN_USE - 1) { // Si c'est le dernier, on manage les blocs restants
            args[i].end += remainder;
        }
        if (init) { // Si on doit initialiser
            if (pthread_create(&threads[i], NULL, init_blocks_lock_semaphore_range, &args[i]) != 0) {
                goto cleanup;
            }
        } else { // Si on doit détruire
            if (pthread_create(&threads[i], NULL, destroy_blocks_lock_semaphore_range, &args[i]) != 0) {
                goto cleanup;
            }
        }
    }

    for (int i = 0; i < NB_THREAD_CAN_USE; i++) { // Attend la fin des threads qui initialisent les sémaphores
        void *ret;
        if (pthread_join(threads[i], &ret) != 0 || ret == (void *)EXIT_FAILURE) {
            fprintf(stderr, "Error encountered in a thread\n");
            goto cleanup;
        }
    }

    unlock_block_range(fd, place, nb_blocks);

    munmap(blcks, block_size * nb_blocks);
    return EXIT_SUCCESS;

cleanup:
    unlock_block_range(fd, place, nb_blocks);
    munmap(blcks, block_size * nb_blocks);
    return EXIT_FAILURE;
}

int manage_container_mount(int fd, bool mount) {
    size_t block_size = get_block_size();

    // On récupère d'abord les informations du superblock
    struct super_block *sp = mmap(NULL, block_size, PROT_READ, MAP_SHARED, fd,
                                  0); // On récupère le super_block en local vu que c'est en lecture seule
    if (sp == MAP_FAILED) {
        fprintf(stderr, "Error while projecting %d descriptor to read super block.\n", fd);
        return EXIT_FAILURE;
    }
    if (lock_block_range(fd, true, 0, 1) != EXIT_SUCCESS) {
        munmap(sp, block_size);
        return EXIT_FAILURE;
    }
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *thread = verify_sha1_for_a_bloc_range((struct block *)sp, 1, 1);

    int32_t nb_blocks_before_inodes =
        sp->data.nb_b - sp->data.nb_i - sp->data.nb_a; // On lit le nombre de blocs avant les inodes
    int32_t nb_inodes = sp->data.nb_i;
    for (unsigned i = 0; i < nb_threads_for_sha1; i++) {
        pthread_join(thread[i], NULL);
    }
    if (unlock_block_range(fd, 0, 1) != EXIT_SUCCESS) {
        free(thread);
        munmap(sp, block_size);
        return EXIT_FAILURE;
    }
    free(thread);
    munmap(sp, block_size);

    // On initialise ensuite les sémaphores de lock
    return manage_blocks_lock_semaphores(fd, nb_blocks_before_inodes, nb_inodes,
                                         mount); // On continue sur le manage sur les blocs
}
