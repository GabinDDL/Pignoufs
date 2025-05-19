#include "container_utils.h"

#include "../structures/block_info.h"

#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

int32_t get_nb_bitmaps(int32_t nb_blocks) {
    return (nb_blocks + EFFECTIVE_BLOCK_SIZE * CHAR_BIT - 1) / (EFFECTIVE_BLOCK_SIZE * CHAR_BIT);
}

int32_t get_nb_blocks(int32_t nb_inodes, int32_t nb_allocatable) {
    int32_t estimate_nbb = nb_inodes + nb_allocatable + 1; // 1 pour le superblock

    while (1) { // Boucle pour calculer le nombre de bitmaps et le nouveau nombre de blocs
        int32_t nb_bitmaps = get_nb_bitmaps(estimate_nbb);

        int32_t new_nbb = 1 + nb_inodes + nb_allocatable + nb_bitmaps;

        if (new_nbb == estimate_nbb) { // Le système a besoin de plus de bitmaps en comptant les bitmaps en plus
            break;
        }
        estimate_nbb = new_nbb;
    }
    return estimate_nbb;
}

int open_container_to_read(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("Error while opening the container");
        return -1;
    }
    return fd;
}

int open_container_to_read_write(const char *path) {
    int fd = open(path, O_RDWR);
    if (fd == -1) {
        perror("Error while opening the container");
        return -1;
    }
    return fd;
}

void cleanup_threads(pthread_t *threads, unsigned nb) {
    if (threads != NULL) {
        for (unsigned i = 0; i < nb; i++) {
            pthread_join(threads[i], NULL);
        }
        free(threads);
    }
}

int get_prot_for_read_write(bool to_read) {
    if (to_read) {
        return PROT_READ;
    } else {
        return PROT_READ | PROT_WRITE;
    }
}
