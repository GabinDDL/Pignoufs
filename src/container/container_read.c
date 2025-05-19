#include "container_read.h"

#include "container_block_management.h"
#include "container_load.h"
#include "container_utils.h"

#include <stdio.h>

int print_inode_block(int fd, const struct inode_block *inode) {
    /* Récupération de toutes les adresses de données */
    size_t nb_blocks = compute_nb_block_data_with_size(inode->data.size);
    int *addrs_read = get_nb_last_data_blocks_addresses_of_file(fd, inode, nb_blocks);

    if (addrs_read == NULL) {
        perror("Error while retrieving addresses of data block !");
        return EXIT_FAILURE;
    }

    /* Boucle de chargement des blocs */
    size_t bytes_to_read = inode->data.size;
    for (size_t i = 0; i < nb_blocks; i++) {
        pthread_t *threads_read = NULL;
        int nb_threads = 1;

        struct data_block *data_block =
            (struct data_block *)load_block(fd, addrs_read[i], false, nb_threads, &threads_read);

        if (data_block == NULL) {
            perror("Error : load block !");
            return EXIT_FAILURE;
        }

        size_t size_to_read = (bytes_to_read > EFFECTIVE_BLOCK_SIZE) ? EFFECTIVE_BLOCK_SIZE : bytes_to_read;

        /* Boucle d'affichage des charactères */
        for (size_t j = 0; j < size_to_read; j++)
            printf("%c", data_block->data[j]);

        cleanup_threads(threads_read, nb_threads);
        cleanup_block(fd, (struct block *)data_block, addrs_read[i]);

        bytes_to_read -= size_to_read;
    }

    free(addrs_read);
    return EXIT_SUCCESS;
}

ssize_t get_nb_free_byte_of_container(int fd) {
    struct super_block *sp = get_super_block_to_read(fd);

    size_t nbf_to_check = sp->data.nb_f;
    size_t nb_free_byte_of_inodes = 0;
    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_i - sp->data.nb_a;
    for (unsigned i = 0; i < sp->data.nb_i && nbf_to_check > 0; i++) {
        pthread_t *threads = NULL;
        size_t nb_threads_for_sha1 = 1;
        struct inode_block *inode = load_inode_block(fd, i, true, nb_bitmaps, nb_threads_for_sha1, &threads);
        if (inode == NULL) {
            return -1;
        }
        if (is_existing_file(inode)) {
            nbf_to_check--;
            nb_free_byte_of_inodes += EFFECTIVE_BLOCK_SIZE - inode->data.size % EFFECTIVE_BLOCK_SIZE;
        }
        cleanup_threads(threads, nb_threads_for_sha1);
        cleanup_inode_block(fd, inode, i, nb_bitmaps);
    }
    return nb_free_byte_of_inodes + EFFECTIVE_BLOCK_SIZE * sp->data.nb_l;
}
