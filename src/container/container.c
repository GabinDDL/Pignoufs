#include "container.h"
#include "../structures/bitmap_block.h"
#include "../structures/block_info.h"
#include "../structures/super_block.h"
#include "../utils/int_utils.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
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

/**
 * Write size init_block at place of the container fd
 */
int write_container_init_blocks(int fd, struct super_block *init_block, unsigned place, unsigned size) {
    size_t block_size = get_block_size();

    void *map = mmap(NULL, size * block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, place * block_size);

    if (map == MAP_FAILED) {
        fprintf(stderr, "Error while projecting %d descriptor to write blocks.\n", fd);
        return EXIT_FAILURE;
    }
    for (unsigned i = 0; i < size; i++) {
        memcpy(map + i * block_size, init_block, block_size);
    }
    if (msync(map, size * block_size, MS_SYNC) < 0) {
        fprintf(stderr, "Error while sync %d descriptor to write blocks.\n", fd);
    }
    munmap(map, size * block_size);
    return EXIT_SUCCESS;
}

/**
 * Init the superblock of fd container
 */
int init_superblock(int fd, int32_t nb_blocks, int32_t nb_inodes, int32_t nb_allocables) {
    struct super_block *sp = get_init_super_block(nb_blocks, nb_inodes, nb_allocables);
    if (write_container_init_blocks(fd, sp, 0, 1) == EXIT_FAILURE) {
        fprintf(stderr, "Error while writing superblock for %d descritor.\n", fd);
        free(sp);
        return EXIT_FAILURE;
    }
    free(sp);
    return EXIT_SUCCESS;
}

/**
 * Init every bitmap blocks of fd container
 */
int init_bitmap_blocks(int fd, int32_t nb_blocks, int32_t nb_bitmaps) {
    size_t block_size = get_block_size();
    void *map = mmap(NULL, nb_bitmaps * block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
                     block_size); // Projection on every bitmaps

    if (map == MAP_FAILED) {
        fprintf(stderr, "Error while projecting %d descriptor to write blocks.\n", fd);
        return EXIT_FAILURE;
    }

    struct bitmap_block **first_bitmaps =
        get_init_bitmaps_blocks_with_bitmaps(nb_bitmaps);            // List of first bitmaps (with no free blocks)
    struct bitmap_block *free_bitmap = get_init_free_bitmap_block(); // Init blocks for free allocated blocks

    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap();
    size_t first_bitmaps_len = (nb_bitmaps + nb_blocks_per_bitmap) / (nb_blocks_per_bitmap);

    unsigned nb_bitmaps_remaining = nb_bitmaps;

    // First we fill first bitmaps
    for (unsigned i = 0; i < first_bitmaps_len; i++) {
        if (nb_bitmaps_remaining == 1) { // If it is the last
            fill_unused_blocks_of_bitmap(first_bitmaps[i], nb_blocks);
        }
        memcpy(map + i * block_size, first_bitmaps[i], block_size);
        free(first_bitmaps[i]);
        nb_bitmaps_remaining--;
    }

    // Then we fill the other bitmaps
    for (unsigned i = first_bitmaps_len; i < nb_bitmaps; i++) {
        if (nb_bitmaps_remaining == 1) { // If it is the last
            fill_unused_blocks_of_bitmap(free_bitmap, nb_blocks);
        }
        memcpy(map + i * block_size, free_bitmap, block_size);
        nb_bitmaps_remaining--;
    }

    free(first_bitmaps);
    free(free_bitmap);

    if (msync(map, nb_bitmaps * block_size, MS_SYNC) < 0) {
        fprintf(stderr, "Error while sync %d descriptor to write blocks.\n", fd);
    }
    munmap(map, nb_bitmaps * block_size);
    return EXIT_SUCCESS;
}

/**
 * Initialize every blocks of fd container
 */
int init_container_blocks(int fd, int32_t nb_blocks, int32_t nb_bitmaps, int32_t nb_inodes, int32_t nb_allocables) {
    if (init_superblock(fd, nb_blocks, nb_inodes, nb_allocables) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
    if (init_bitmap_blocks(fd, nb_blocks, nb_bitmaps) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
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

    if (truncate_container(fd, nb_blocks) == EXIT_FAILURE) {
        goto cleanup;
    }

    if (init_container_blocks(fd, nb_blocks, nb_bitmaps, nb_inodes, nb_allocables) == EXIT_FAILURE) {
        goto cleanup;
    }

    close(fd);
    return EXIT_SUCCESS;

cleanup:
    close(fd);
    return EXIT_FAILURE;
}
