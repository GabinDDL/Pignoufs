#include "block_info.h"

size_t get_block_size() {
    size_t s = sizeof(struct block_info) + EFFECTIVE_BLOCK_SIZE;
    return s;
}

int init_lock_semaphore(struct block_info *block_info) {
    if (sem_init(&block_info->lock_semaphore, 1, 1) < 0) {
        perror("Error while initialising lock semaphore");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

int destroy_lock_semaphore(struct block_info *block_info) {
    if (sem_destroy(&block_info->lock_semaphore) < 0) {
        perror("Error while closing lock semaphore");
        return EXIT_FAILURE;
    }
    memset(&block_info->lock_semaphore, 0, sizeof(sem_t));
    return EXIT_SUCCESS;
}
