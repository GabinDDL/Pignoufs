#include "container.h"

/**
 * Retourne le nombre de bitmaps à l'intérieur du système de fichier avec nb_blocks blocs
 */
int32_t get_nb_bitmaps(int32_t nb_blocks) {
    return (nb_blocks + EFFECTIVE_BLOCK_SIZE * CHAR_BIT - 1) / (EFFECTIVE_BLOCK_SIZE * CHAR_BIT);
}

/**
 * Retourne le nombre de blocs considérant le nombre d'inodes et de blocs allouables pour calculer
 * le nombre totals de blocs avec en plus le superblock et les bitmaps
 */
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

/**
 * Crée un conteneur au chemin qui ne devrait pas déjà exister
 */
int create_container(char *path) {
    int fd = open(path, O_RDWR | O_CREAT | O_EXCL, 0600); // Seulement l'utilisateur peut accéder au conteneur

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
 * Tronque le conteneur avec le nombre de blocs qui devrait être à l'intérieur
 */
int truncate_container(int fd, int32_t nb_blocks) {
    if (ftruncate(fd, nb_blocks * (EFFECTIVE_BLOCK_SIZE + sizeof(struct block_info))) < 0) {
        fprintf(stderr, "Problem while truncating container.\n");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * Ecrit size init_block à place du conteneur au descripteur fd
 */
int write_container_init_blocks(int fd, void *init_block, unsigned place, unsigned size) {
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
 * Initialise le superblock pour un descripteur du conteneur
 */
int init_superblock(int fd, int32_t nb_blocks, int32_t nb_inodes, int32_t nb_allocatable) {
    struct super_block *sp = get_init_super_block(nb_blocks, nb_inodes, nb_allocatable);
    if (write_container_init_blocks(fd, sp, 0, 1) == EXIT_FAILURE) {
        fprintf(stderr, "Error while writing superblock for %d descritor.\n", fd);
        free(sp);
        return EXIT_FAILURE;
    }
    free(sp);
    return EXIT_SUCCESS;
}

/**
 * Initialise tout les bitmaps pour un descripteur de conteneur
 */
int init_bitmap_blocks(int fd, int32_t nb_blocks, int32_t nb_bitmaps) {
    size_t block_size = get_block_size();
    void *map = mmap(NULL, nb_bitmaps * block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd,
                     block_size); // Projection sur tout les bitmaps

    if (map == MAP_FAILED) {
        fprintf(stderr, "Error while projecting %d descriptor to write blocks.\n", fd);
        return EXIT_FAILURE;
    }

    struct bitmap_block **first_bitmaps =
        get_init_bitmaps_blocks_with_bitmaps(nb_bitmaps); // Liste des premiers bitmaps (sans les blocs libres)
    struct bitmap_block *free_bitmap = get_init_free_bitmap_block(); // Bloc d'initialisation pour les blocs non alloués

    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap();
    size_t first_bitmaps_len = (nb_bitmaps + nb_blocks_per_bitmap) / (nb_blocks_per_bitmap);

    unsigned nb_bitmaps_remaining = nb_bitmaps;

    // Premièrement on remplit les premiers bitmaps
    for (unsigned i = 0; i < first_bitmaps_len; i++) {
        if (nb_bitmaps_remaining == 1) { // Si c'est le dernier
            fill_unused_blocks_of_bitmap(first_bitmaps[i], nb_blocks);
        }
        memcpy(map + i * block_size, first_bitmaps[i], block_size);
        free(first_bitmaps[i]);
        nb_bitmaps_remaining--;
    }

    // Puis on remplit les autres bitmaps
    for (unsigned i = first_bitmaps_len; i < nb_bitmaps; i++) {
        if (nb_bitmaps_remaining == 1) { // Si c'est le dernier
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

int init_inode_blocks(int fd, int32_t nb_bitmaps, int32_t nb_inodes) {
    struct inode_block *ip = get_init_free_inode_block();
    if (write_container_init_blocks(fd, ip, 1 + nb_bitmaps, nb_inodes) ==
        EXIT_FAILURE) { // Placer après le superblock et les bitmaps
        fprintf(stderr, "Error while writing inode blocks for %d descritor.\n", fd);
        free(ip);
        return EXIT_FAILURE;
    }
    free(ip);
    return EXIT_SUCCESS;
}

int init_allocatable_blocks(int fd, int32_t nb_bitmaps, int32_t nb_inodes, int32_t nb_allocatable_blocks) {
    struct allocatable_block *ab = get_init_free_allocatable_block();
    if (write_container_init_blocks(fd, ab, 1 + nb_bitmaps + nb_inodes, nb_allocatable_blocks) == EXIT_FAILURE) {
        fprintf(stderr, "Error while writing address blocks for %d descritor.\n", fd);
        free(ab);
        return EXIT_FAILURE;
    }

    free(ab);
    return EXIT_SUCCESS;
}

/**
 * Initialise tout les blocs avec comme descripteur de conteneur fd
 */
int init_container_blocks(int fd, int32_t nb_blocks, int32_t nb_bitmaps, int32_t nb_inodes, int32_t nb_allocatable) {
    if (init_superblock(fd, nb_blocks, nb_inodes, nb_allocatable) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
    if (init_bitmap_blocks(fd, nb_blocks, nb_bitmaps) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
    if (init_inode_blocks(fd, nb_bitmaps, nb_inodes) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
    if (init_allocatable_blocks(fd, nb_bitmaps, nb_inodes, nb_allocatable) == EXIT_FAILURE) {
        return EXIT_FAILURE;
    }
    perror("TODO Init blocks");
    return EXIT_FAILURE;
}

int init_container(char *path, int32_t nb_inodes, int32_t nb_allocatable) {
    if (nb_inodes < 0 || nb_allocatable < 0) {
        fprintf(stderr, "Values of inodes or allocatable should not be negatives");
        return EXIT_FAILURE;
    }
    int fd = create_container(path);
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int32_t nb_blocks = get_nb_blocks(nb_inodes, nb_allocatable);
    int32_t nb_bitmaps = get_nb_bitmaps(nb_blocks);

    if (truncate_container(fd, nb_blocks) == EXIT_FAILURE) {
        goto cleanup;
    }

    if (init_container_blocks(fd, nb_blocks, nb_bitmaps, nb_inodes, nb_allocatable) == EXIT_FAILURE) {
        goto cleanup;
    }

    close(fd);
    return EXIT_SUCCESS;

cleanup:
    close(fd);
    return EXIT_FAILURE;
}
