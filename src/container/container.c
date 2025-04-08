#include "container.h"
#include "../structures/block_info.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

/**
 * Returns the number of bitmaps inside a file system with nb_blocks blocks
 */
int32_t get_nb_bitmaps(int32_t nb_blocks) {
    return (nb_blocks + EFFECTIVE_BLOCK_SIZE * CHAR_BIT - 1) / (EFFECTIVE_BLOCK_SIZE * CHAR_BIT);
}

/**
 * Returns the number of blocks considering numbers of superbloc, bitmap, inode and allocable blocks.
 *
 */
int32_t get_nb_blocks(int32_t nb_inodes, int32_t nb_allocables) {
    int32_t estimate_nbb = nb_inodes + nb_allocables + 1; // 1 for superbloc

    while (1) { // Loop to compute nb_bitmaps and new nbb
        int32_t nb_bitmaps = get_nb_bitmaps(estimate_nbb);

        int32_t new_nbb = 1 + nb_inodes + nb_allocables + nb_bitmaps;

        if (new_nbb == estimate_nbb) { // The system needs more bitmaps for bitmaps
            break;
        }
        estimate_nbb = new_nbb;
    }
    return estimate_nbb;
}

/**
 * Create a container to the path which shouldn't already exist
 */
int create_container(char *path) {
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600); // Only the user can access to the container

    if (fd < 0) {
        if (errno == EEXIST) {
            fprintf(stderr, "The container %s already exists.\n", path);
        } else {
            fprintf(stderr, "Error while opening %s.\n", path);
        }
    }
    return fd;
}

/**
 * Truncate the container with the number of blocks which should be inside it
 */
int truncate_container(int fd, int32_t nb_blocks) {
    if (ftruncate(fd, nb_blocks * (EFFECTIVE_BLOCK_SIZE + sizeof(struct block_info))) < 0) {
        fprintf(stderr, "Problem while truncating container.\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int init_container_blocks(int32_t nb_blocks, int32_t nb_bitmaps, int32_t nb_inodes, int32_t nb_allocables) {
    // TODO Init superblock
    // TODO Init bitmaps
    // TODO Init nb_inodes
    // TODO Init nb_allocables
    perror("TODO Init blocks");
    return EXIT_FAILURE;
}

/**
 * Initialize container in regular file at path, with the number of inode and allocable blocks
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocables) {
    if (nb_inodes < 0 || nb_allocables < 0) {
        fprintf(stderr, "Values of inodes or allocables should not be negatives");
        return EXIT_FAILURE;
    }
    int fd = create_container(path);
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int32_t nb_blocks = get_nb_blocks(nb_inodes, nb_allocables);
    int32_t nb_bitmaps = get_nb_bitmaps(nb_blocks);

    if (init_container_blocks(nb_blocks, nb_bitmaps, nb_inodes, nb_allocables) == EXIT_FAILURE) {
        goto cleanup;
    }

    if (truncate_container(fd, nb_blocks) == EXIT_FAILURE) {
        goto cleanup;
    }

    close(fd);
    return EXIT_SUCCESS;

cleanup:
    close(fd);
    return EXIT_FAILURE;
}
