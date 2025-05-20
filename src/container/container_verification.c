#include "container_verification.h"

#include "../structures/allocatable_block.h"
#include "../structures/block.h"
#include "container_load.h"
#include "container_sha1.h"
#include "container_utils.h"

#include <limits.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

/**
 * Retourne true si la taille du conteneur est cohérente avec le nombre de bloc
 */
static bool verify_size_of_container(int fd, unsigned nb_blocks) {
    struct stat st;
    if (fstat(fd, &st) == -1) {
        perror("fstat");
        close(fd);
        return 1;
    }
    // Vérifie si la taille du conteneur est le nombre de blocs
    return st.st_size == nb_blocks * sizeof(struct block);
}

/**
 * Retourne true si le magic number du super bloc est valide
 */
static bool verify_magic_number(const struct super_block *sp) {
    for (unsigned i = 0; i < MAGIC_NUMBER_SIZE; i++) {
        if (sp->data.magic[i] != MAGIC_NUMBER[i]) { // Vérifie les caractères du magic numbe
            return false;
        }
    }
    return true;
}

/**
 * Retourne true si les données du super bloc sont cohérentes
 */
static bool verify_coherence_superblock_data(const struct super_block *sp) {
    unsigned nb_bitmaps = get_nb_bitmaps(sp->data.nb_b);

    if (sp->data.nb_b != 1 + nb_bitmaps + sp->data.nb_i + sp->data.nb_a) { // Tout les blocs sont comptés
        fprintf(stderr, "Problem with number of blocks of superblock.\n");
        return false;
    }
    if (sp->data.nb_l > sp->data.nb_a) { // C'est impossible d'avoir plus de bloc allouable que de bloc libre
        fprintf(stderr, "Problem with number of free blocks.\n");
        return false;
    }
    if (sp->data.nb_f > sp->data.nb_i) { // C'est impossible d'avoir plus de fichier que d'inode
        fprintf(stderr, "Problem with number of files.\n");
        return false;
    }
    return true;
}

/**
 * Returns true if type of blocks is coherent with its place and super bloc data
 */
static bool verify_types_of_blocks(const struct super_block *sp, const struct block *blocks) {
    unsigned nb_bitmaps = sp->data.nb_b - sp->data.nb_a - sp->data.nb_i - 1;

    if (blocks[0].info.type != Super) { // Le premier bloc doit être un super bloc
        fprintf(stderr, "Problem with type of superblock.\n");
        return false;
    }
    for (unsigned i = 1; i < 1 + nb_bitmaps; i++) {
        if (blocks[i].info.type != BitMap) { // Les suivants doivent être des bitmaps
            fprintf(stderr, "Problem with type of bitmap.\n");
            return false;
        }
    }
    unsigned current_nb_f = 0; // Pour compter le nombre de fichier
    for (unsigned i = 1 + nb_bitmaps; i < 1 + nb_bitmaps + sp->data.nb_i; i++) {
        if (blocks[i].info.type != INode) { // Les suivants sont des inodes
            fprintf(stderr, "Problem with type of inode.\n");
            return false;
        }
        if (is_existing_file((struct inode_block *)&blocks[i])) { // Si c'est un fichier
            current_nb_f++;
        }
    }
    if (current_nb_f != sp->data.nb_f) { // On vérifie le nombre de fichier
        fprintf(stderr, "Problem with number of file allocated.\n");
        return false;
    }
    unsigned current_nb_l = 0; // Pour compter le nombre de bloc libre
    for (unsigned i = 1 + nb_bitmaps + sp->data.nb_i; i < 1 + nb_bitmaps + sp->data.nb_i + sp->data.nb_a; i++) {
        if (blocks[i].info.type != AllocatableFree && blocks[i].info.type != Data &&
            blocks[i].info.type != SimpleIndirection &&
            blocks[i].info.type != DoubleIndirection) { // Les suivants sont des blocs allouable
            fprintf(stderr, "Problem with type of allocatable block.\n");
            return false;
        }
        if (blocks[i].info.type == AllocatableFree) { // Si il est libre
            current_nb_l++;
        }
    }
    if (current_nb_l != sp->data.nb_l) { // On vérifie le nombre de bloc libre
        fprintf(stderr, "Problem with number of block allocated.\n");
        return false;
    }
    return true;
}

/**
 * Returns true if the type or existence of block is coherent with the allocation in bitmap
 */
static bool verify_allocated(const struct super_block *sp, const struct block *blocks) {
    unsigned nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_i - sp->data.nb_a;

    unsigned current_bitmap = 0;        // Id du bitmap courant
    struct bitmap_block *bitmap = NULL; // Bitmap courant

    for (unsigned i = 0; i < sp->data.nb_b; i++) {        // On vérifie tout les blocs
        if (i % (EFFECTIVE_BLOCK_SIZE * CHAR_BIT) == 0) { // Si on doit passer à un autre bitmap
            current_bitmap++;
            bitmap = (struct bitmap_block *)&blocks[current_bitmap];
        }
        unsigned current_bit = i % CHAR_BIT;                           // On passe au bit suivant
        unsigned current_byte = (i / CHAR_BIT) % EFFECTIVE_BLOCK_SIZE; // On passe à l'octet suivant

        unsigned value_bit = (bitmap->data.blocks[current_byte] &
                              (1 << (CHAR_BIT - current_bit - 1))); // On calcule le bit courant du bitmap
        if (i < 1 + nb_bitmaps) {                                   // Si c'est un super bloc ou un bitmap
            if (value_bit > 0) {                                    // Si il est libre
                fprintf(stderr, "Problem with allocation of superblock or bitmap in bitmap.\n");
                return false;
            }
        } else if (i < 1 + nb_bitmaps + sp->data.nb_i) { // Si c'est un inode
            struct inode_block *current_inode = (struct inode_block *)&blocks[i];

            if ((value_bit > 0 && is_existing_file(current_inode)) ||
                (value_bit == 0 &&
                 !is_existing_file(current_inode))) { // Si il est libre et existe ou non libre et existe pas
                fprintf(stderr, "Problem with allocation of inode in bitmap.\n");
                return false;
            }
        } else { // Si c'est un bloc allouable
            struct allocatable_block *current_allocatable_block = (struct allocatable_block *)&blocks[i];
            if ((value_bit > 0 && current_allocatable_block->info.type != AllocatableFree) ||
                (value_bit == 0 && current_allocatable_block->info.type ==
                                       AllocatableFree)) { // Si il est libre et non libre dans le bitmap ou non libre
                                                           // et libre dans le bitmap

                fprintf(stderr, "Problem with allocation of allocatable block in bitmap.\n");
                return false;
            }
        }
    }
    return true;
}

/**
 * Verifie que les fichiers ont une quantité de blocs allouables correspondant à leurs tailles
 */
// static bool verify_size_file(const struct super_block *sp, const struct block *blocks) {
//     int nb_inodes = sp->data.nb_i;
//     int nb_bitmaps = get_nb_bitmaps(sp->data.nb_b);
//
//     for(int i = 0; i < nb_inodes; i++){
//         struct inode_block *inode = &blocks[1 + nb_bitmaps + i];
//
//         if(!is_existing_file(inode)) continue;
//
//         int file_size = inode->data.size;
//         int expected_size = (file_size + sizeof(struct block) - 1) / sizeof(struct block);
//
//         int cpt = 0;
//         for(int j = 0; j < (INODE_NB_ADDRESS - 1) ; j++){
//
//         }
//
//         if(expected_size != cpt){
//             fprintf(stderr, "Error : The size expected for the file %s doesn't match the actual !",
//             inode->data.name); return false;
//         }
//     }
//
//     return EXIT_SUCCESS;
// }

int verify_container(int fd) {
    if (manage_container_mount(fd, false) != EXIT_SUCCESS) { // On démonte le système de fichier
        fprintf(stderr, "Container failed to be unmounted.\n");
        return EXIT_FAILURE;
    }

    printf("Container successfully unmounted.\n");
    struct super_block *sp = get_super_block_to_read(fd);

    if (!verify_size_of_container(fd, sp->data.nb_b)) { // On vérifie la taille du conteneur
        fprintf(stderr, "Problem with size of container.\n");
        return EXIT_FAILURE;
    }
    if (!verify_magic_number(sp)) { // On vérifie le magic number
        fprintf(stderr, "Problem with magic number of container.\n");
        return EXIT_FAILURE;
    }
    if (!verify_coherence_superblock_data(sp)) { // On vérifie la cohérence des informations du super bloc
        fprintf(stderr, "Problem with superblock data.\n");
        return EXIT_FAILURE;
    }
    struct block *blocks = load_nb_first_blocks(fd, sp->data.nb_b); // On load tout les blocs
    if (blocks == NULL) {
        return EXIT_FAILURE;
    }

    unsigned nb_threads_for_sha1 = 3;
    pthread_t *threads = verify_sha1_for_a_bloc_range(blocks, sp->data.nb_b,
                                                      nb_threads_for_sha1); // On vérifie le SHA-1 de tout les blocs

    int res = EXIT_SUCCESS;

    if (!verify_types_of_blocks(sp, blocks)) { // On vérifie les types de tout les blocs
        res = EXIT_FAILURE;
        fprintf(stderr, "Problem with type of blocks.\n");
    } else if (!verify_allocated(sp, blocks)) { // On vérifie l'allocation dans les bitmaps de tout les blocs
        res = EXIT_FAILURE;
        fprintf(stderr, "Problem with allocation of blocks.\n");
    }

    for (unsigned i = 0; i < nb_threads_for_sha1; i++) { // On check les threads de vérification de SHA-1
        void *retval;
        pthread_join(threads[i], &retval);
        if ((int)(intptr_t)retval != EXIT_SUCCESS) {
            fprintf(stderr, "Problem with SHA1.\n");
            res = EXIT_FAILURE;
        }
    }
    // On cleanup
    free(threads);
    cleanup_nb_first_blocks(fd, blocks, sp->data.nb_b);
    cleanup_super_block(fd, sp);
    return res;
}
