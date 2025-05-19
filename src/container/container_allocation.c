#include "container_allocation.h"

#include "../structures/allocatable_block.h"
#include "../utils/hash.h"
#include "../utils/int_utils.h"
#include "container_utils.h"

#include <limits.h>
#include <stdio.h>

/**
 * Désalloue l'inode de l'adresse donné de la bitmap et l'initialise en tant que fichier
 */
static int deallocate_allocated_inode(int fd, struct inode_block_with_address *inodewa, size_t nb_bitmaps,
                                      size_t nb_inodes) {
    if (inodewa->addr < 0 || inodewa->addr < 1 + nb_bitmaps ||
        inodewa->addr >= 1 + nb_bitmaps + nb_inodes) { // Si l'adresse n'est pas celle d'une inode
        fprintf(stderr, "Given address %d is not a inode address\n", inodewa->addr);
        return EXIT_FAILURE;
    }
    int res = EXIT_FAILURE;
    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap();
    size_t nb_threads_for_sha1 = 1;
    size_t idx_bitmap = (inodewa->addr / nb_blocks_per_bitmap); // Place du bitmap dans le système
    pthread_t *threads = NULL;

    struct bitmap_block *bitmap = load_bitmap_block(fd, idx_bitmap, false, nb_threads_for_sha1, &threads);
    if (bitmap == NULL) {
        return res;
    }

    size_t byte_num = (inodewa->addr % nb_blocks_per_bitmap) / CHAR_BIT; // Numéro d'octet de l'adresse
    size_t bit_num = (inodewa->addr % nb_blocks_per_bitmap) % CHAR_BIT;  // Numéro de bit de l'adresse
    if ((bitmap->data.blocks[byte_num] & (1 << (7 - bit_num))) != 0) {   // Si l'adresse n'est pas allouée
        perror("Cannot deallocate non allocate address");
        cleanup_threads(threads, nb_threads_for_sha1);
        goto cleanup;
    }
    cleanup_threads(threads, nb_threads_for_sha1);
    set_dealloc_file_inode_block(inodewa->inode);
    bitmap->data.blocks[byte_num] = bitmap->data.blocks[byte_num] | (1 << (7 - bit_num)); // On désalloue le block
    get_hash_of(&bitmap->data, EFFECTIVE_BLOCK_SIZE, bitmap->info.hash);
    res = EXIT_SUCCESS;

cleanup:
    cleanup_bitmap_block(fd, bitmap, idx_bitmap);
    return res;
}

int deallocate_inode_block(int fd, struct inode_block_with_address *inodewa, struct super_block *sp) {
    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_i - sp->data.nb_a;
    size_t nb_inodes = sp->data.nb_i;
    if (deallocate_allocated_inode(fd, inodewa, nb_bitmaps, nb_inodes) == EXIT_FAILURE) { // On désalloue l'inode
        return EXIT_FAILURE;
    }
    sp->data.nb_f--; // On a un fichier en moins
    get_hash_of(&sp->data, EFFECTIVE_BLOCK_SIZE, sp->info.hash);

    return EXIT_SUCCESS;
}

/**
 * On initialise l'inode l'adresse addr avec comme nom name et comme flags flags, en vérifiant son
 * block et en occupant son index de bitmap
 */
static int initialize_inode(int fd, size_t idx_inode, const char *name, uint32_t flags, unsigned nb_threads_for_sha1,
                            size_t nb_bitmaps, struct bitmap_block *bitmap, size_t byte_idx, size_t bit_idx) {
    pthread_t *threads = NULL;
    struct inode_block *file =
        load_inode_block(fd, idx_inode, false, nb_bitmaps, nb_threads_for_sha1, &threads); // On load l'inode
    if (file == NULL) {
        return EXIT_FAILURE;
    }
    cleanup_threads(threads, nb_threads_for_sha1); // On attend la fin des threads de vérification avant de le changer

    if (set_init_file_inode_block(file, flags, name) !=
        EXIT_SUCCESS) { // On set le fichier d'initialisation et cleanup si erreur
        cleanup_inode_block(fd, file, idx_inode, nb_bitmaps);
        return EXIT_FAILURE;
    }

    bitmap->data.blocks[byte_idx] &= ~(1 << (7 - bit_idx));              // On change le bit du bitmap
    get_hash_of(&bitmap->data, EFFECTIVE_BLOCK_SIZE, bitmap->info.hash); // On change le hash

    cleanup_inode_block(fd, file, idx_inode, nb_bitmaps); // On cleanup l'inode

    return EXIT_SUCCESS;
}

/**
 * Alloue un block d'inode dans les bitmaps en augmentant le nombre de fichiers alloués en donnant son nom et le
 * superblock du conteneur
 */
static int allocate_free_inode(int fd, const char *name, size_t nb_bitmaps, size_t nb_inodes) {
    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap(); // Nombre de blocs par bitmap
    size_t num_current_bitmap =
        (1 + nb_bitmaps) / nb_blocks_per_bitmap; // Numéro du bitmap courant et initialisé au premier bitmap à visiter
    size_t current_byte = ((1 + nb_bitmaps) % nb_blocks_per_bitmap) / CHAR_BIT; // Numéro de l'octet courant
    size_t current_bit = ((1 + nb_bitmaps) % nb_blocks_per_bitmap) % CHAR_BIT;  // Numéro du bit courant

    unsigned nb_threads_for_sha1 = 1; // Nombre de threads pour les vérifications
    pthread_t *threads = NULL;        // Threads de vérification des bitmaps
    struct bitmap_block *current_bitmap = load_bitmap_block(fd, num_current_bitmap, false, nb_threads_for_sha1,
                                                            &threads); // Load du bitmap courant initial

    if (current_bitmap == NULL) { // Erreur du load
        return -1;
    }
    for (size_t i = 0; i < nb_inodes; i++) {                                // On parcourt les inodes possibles
        if (i != 0 && ((i + nb_bitmaps + 1) % nb_blocks_per_bitmap) == 0) { // Si on doit passer à un autre bitmap
            cleanup_threads(
                threads,
                nb_threads_for_sha1); // On attend la fin de vérification des threads du bitmap anciennement courant
            cleanup_bitmap_block(fd, current_bitmap,
                                 num_current_bitmap); // On cleanup le load du bitmap anciennement courant

            num_current_bitmap++; // On passe au nouveau bitmap
            current_bitmap = load_bitmap_block(fd, num_current_bitmap, false, nb_threads_for_sha1,
                                               &threads); // On load ce nouveau bitmap
            if (current_bitmap == NULL) {                 // Erreur lors du load
                return -1;
            }
            current_byte = 0; // L'octet reviens à 0
            current_bit = 0;  // Le bit reviens à 0
        }
        uint8_t byte = current_bitmap->data.blocks[current_byte]; // Valeur de l'octet courant
        if ((byte & (1 << (7 - current_bit))) > 0) {              // Si le bloc du bit courant est libre
            cleanup_threads(threads, nb_threads_for_sha1);        // On attend la fin des threads de vérification
            int inode_addr = 1 + nb_bitmaps + i;
            uint32_t flags =
                get_flags(true, true, false, false, true); // Le fichiers est initialisé avec tout ses droits

            if (initialize_inode(fd, i, name, flags, nb_threads_for_sha1, nb_bitmaps, current_bitmap, current_byte,
                                 current_bit) != EXIT_SUCCESS) { // Si erreur lors de l'initialisation
                cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap);
                return -1;
            }
            cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap); // On cleanup le load du bitmap courant
            return inode_addr;                                            // On renvoie l'adresse
        }
        current_bit++;                 // On passe au prochain bit
        if (current_bit == CHAR_BIT) { // Si on a dépassé l'octet courant
            current_byte++;            // On passe à l'octet suivant
            current_bit = 0;           // Le bit courant revient à 0
        }
    }
    cleanup_threads(threads, nb_threads_for_sha1);                // On attend la fin des threads de vérification
    cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap); // On cleanup le load du bitmap courant
    perror("No available inodes found");                          // On a pas trouvé de blocs libres
    return -1;
}

int allocate_inode_block(int fd, const char *name, struct super_block *sp) {
    if (sp->data.nb_i <= sp->data.nb_f) { // Si il y a déjà trop de fichiers alloués
        fprintf(stderr, "Cannot allocate more than %d file on your system.\n", sp->data.nb_i);
        return -1;
    }
    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_a - sp->data.nb_i;
    size_t nb_inodes = sp->data.nb_i;

    int addr = allocate_free_inode(fd, name, nb_bitmaps, nb_inodes); // On essaye d'allouer une adresse d'inode
    if (addr == -1) {                                                // Le bloc n'a pas été alloué
        return -1;
    }
    sp->data.nb_f += 1; // On augment le nombre de fichier alloués
    get_hash_of(&sp->data, EFFECTIVE_BLOCK_SIZE, sp->info.hash);

    return addr;
}

/**
 * Set le bloc allouable en désalloué en le vérifiant en même temps
 */
static int set_deallocated_allocatable_block(int fd, size_t idx, size_t nb_threads_for_sha1, size_t nb_bitmaps,
                                             size_t nb_inodes, struct bitmap_block *bitmap, size_t byte_num,
                                             size_t bit_num) {
    pthread_t *threads = NULL;
    struct allocatable_block *b =
        load_allocatable_block(fd, idx, false, nb_bitmaps, nb_inodes, nb_threads_for_sha1, &threads);
    cleanup_threads(threads, nb_threads_for_sha1);
    set_dealloc_allocatable_block(b);
    bitmap->data.blocks[byte_num] = bitmap->data.blocks[byte_num] | (1 << (7 - bit_num)); // On désalloue le block
    cleanup_allocatable_block(fd, b, idx, nb_bitmaps, nb_inodes);
    return EXIT_SUCCESS;
}

/**
 * Désalloue le plus possible de blocs de la liste et renvoie le nombre de blocs de nouveau libre
 */
static int deallocate_allocated_allocatable_blocks(int fd, int *block_addrs, size_t size, size_t nb_bitmaps,
                                                   size_t nb_inodes, size_t nb_allocatable) {
    for (unsigned i = 0; i < size; i++) {
        if (block_addrs[i] < (1 + nb_bitmaps + nb_inodes) ||
            block_addrs[i] >= 1 + nb_bitmaps + nb_inodes + nb_allocatable) {
            perror("There is an incorrect address in the list");
            return -1;
        }
    }
    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap();
    size_t nb_threads_for_sha1 = 1;

    struct bitmap_block *current_bitmap = NULL; // Le bitmap courant
    size_t num_bitmap;
    pthread_t *threads;

    size_t nb_deallocated_blocks = 0;

    for (unsigned i = 0; i < size; i++) {
        size_t num_current_bitmap = (block_addrs[i] / nb_blocks_per_bitmap); // Numéro du bitmap courant
        if (current_bitmap == NULL || num_current_bitmap != num_bitmap) {
            num_bitmap = num_current_bitmap;
            if (current_bitmap != NULL) {
                if (threads != NULL) {
                    cleanup_threads(threads, nb_threads_for_sha1);
                    threads = NULL;
                }
                get_hash_of(&current_bitmap->data, EFFECTIVE_BLOCK_SIZE, current_bitmap->info.hash);
                cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap);
            }
            current_bitmap = load_bitmap_block(fd, num_bitmap, false, nb_threads_for_sha1, &threads);
        }
        size_t byte_num = (block_addrs[i] % nb_blocks_per_bitmap) / CHAR_BIT;      // Numéro d'octet de l'adresse
        size_t bit_num = (block_addrs[i] % nb_blocks_per_bitmap) % CHAR_BIT;       // Numéro de bit de l'adresse
        if ((current_bitmap->data.blocks[byte_num] & (1 << (7 - bit_num))) != 0) { // Si l'adresse n'est pas allouée
            fprintf(stderr, "Cannot deallocate non allocated address %d\n", block_addrs[i]);
        } else {
            if (threads != NULL) {
                cleanup_threads(threads, nb_threads_for_sha1);
                threads = NULL;
            }
            set_deallocated_allocatable_block(fd, block_addrs[i] - nb_inodes - nb_bitmaps - 1, nb_threads_for_sha1,
                                              nb_bitmaps, nb_inodes, current_bitmap, byte_num,
                                              bit_num); // On set le bloc en désalloué
            nb_deallocated_blocks++;
        }
    }
    if (threads != NULL) {
        cleanup_threads(threads, nb_threads_for_sha1);
    }
    get_hash_of(&current_bitmap->data, EFFECTIVE_BLOCK_SIZE, current_bitmap->info.hash);
    cleanup_bitmap_block(fd, current_bitmap, num_bitmap);
    return nb_deallocated_blocks;
}

int deallocate_allocatable_blocks(int fd, int *block_addrs, size_t size) {
    int res = EXIT_FAILURE;
    // On récupère d'abord les informations du superblock
    if (!is_sorted(block_addrs, size)) { // On veut que la liste soit triée pour pouvoir libérer efficacement les blocs
        perror("The addresses should be sorted");
        return EXIT_FAILURE;
    }
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;
    struct super_block *sp = load_super_block(fd, false, nb_threads_for_sha1, &threads);

    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_i - sp->data.nb_a;
    size_t nb_inodes = sp->data.nb_i;
    size_t nb_allocatable = sp->data.nb_a;
    int nb_deallocated =
        deallocate_allocated_allocatable_blocks(fd, block_addrs, size, nb_bitmaps, nb_inodes,
                                                nb_allocatable); // On récupère le nombre de blocs désalloués

    if (nb_deallocated == -1) { // Il y a eu une erreur
        cleanup_threads(threads, nb_threads_for_sha1);
        goto cleanup;
    }
    cleanup_threads(threads, nb_threads_for_sha1);
    sp->data.nb_l += nb_deallocated; // On a des blocs de libre en plus
    get_hash_of(&sp->data, EFFECTIVE_BLOCK_SIZE, sp->info.hash);

    res = EXIT_SUCCESS;

cleanup:
    cleanup_super_block(fd, sp);
    return res;
}

/**
 * On initialise le block allouable d'adresse addr avec comme type type_block, en vérifiant son
 * block et en occupant son index de bitmap
 */
static int initialize_allocatable_block(int fd, BLOCK_TYPE type_block, size_t idx_block, unsigned nb_threads_for_sha1,
                                        size_t nb_bitmaps, size_t nb_inodes, struct bitmap_block *bitmap,
                                        size_t byte_idx, size_t bit_idx) {
    pthread_t *threads = NULL;
    struct allocatable_block *b =
        load_allocatable_block(fd, idx_block, false, nb_bitmaps, nb_inodes, nb_threads_for_sha1, &threads);
    if (b == NULL) {
        return EXIT_FAILURE;
    }
    cleanup_threads(threads, nb_threads_for_sha1); // On attend la fin des threads de vérification avant de le changer

    if (set_init_allocatable_block(b, type_block) !=
        EXIT_SUCCESS) { // On set le bloc d'initialisation et cleanup si erreur
        cleanup_allocatable_block(fd, b, idx_block, nb_bitmaps, nb_inodes);
        return EXIT_FAILURE;
    }

    bitmap->data.blocks[byte_idx] &= ~(1 << (7 - bit_idx));              // On change le bit du bitmap
    get_hash_of(&bitmap->data, EFFECTIVE_BLOCK_SIZE, bitmap->info.hash); // On change le hash

    cleanup_allocatable_block(fd, b, idx_block, nb_bitmaps, nb_inodes);

    return EXIT_SUCCESS;
}

/**
 * Alloue size allocatable blocks de type donnés en arguments qui doivent être des allocatable blocks
 */
static int *allocate_free_allocatable_blocks(int fd, size_t size, BLOCK_TYPE *type_blocks, size_t nb_bitmaps,
                                             size_t nb_inodes, size_t nb_allocatable) {
    for (unsigned i = 0; i < size; i++) {
        if (type_blocks[i] != Data && type_blocks[i] != SimpleIndirection && type_blocks[i] != DoubleIndirection) {
            perror("Block types has to be allocatable types");
            return NULL;
        }
    }
    int *addrs = malloc(sizeof(int) * size);
    if (addrs == NULL) {
        perror("Error when malloc blocks addresses");
        return NULL;
    }
    size_t nb_blocks_to_find = size;
    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap();
    size_t num_current_bitmap = (1 + nb_bitmaps + nb_inodes) / nb_blocks_per_bitmap;    // Numéro du bitmap courant
    size_t byte_idx = ((1 + nb_bitmaps + nb_inodes) % nb_blocks_per_bitmap) / CHAR_BIT; // Numéro de l'octet courant
    size_t bit_idx = ((1 + nb_bitmaps + nb_inodes) % nb_blocks_per_bitmap) % CHAR_BIT;  // Numéro du bit courant
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;

    struct bitmap_block *current_bitmap = load_bitmap_block(fd, num_current_bitmap, false, nb_threads_for_sha1,
                                                            &threads); // On load le premier bitmap courant
    if (current_bitmap == NULL) {
        free(addrs);
        return NULL;
    }

    bool was_modified = false;                    // Variable de si le dernier bloc a été modifié
    for (size_t i = 0; i < nb_allocatable; i++) { // On parcourt les inodes possibles
        if (i != 0 && ((i + nb_bitmaps + nb_inodes + 1) % nb_blocks_per_bitmap) == 0) { // Si on passe à un autre bitmap
            if (threads != NULL) {
                cleanup_threads(threads, nb_threads_for_sha1);
            }
            if (was_modified) {
                get_hash_of(&current_bitmap->data, EFFECTIVE_BLOCK_SIZE, current_bitmap->info.hash);
                was_modified = false;
            }
            cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap);
            num_current_bitmap++; // On passe au nouveau bitmap
            current_bitmap = load_bitmap_block(fd, num_current_bitmap, false, nb_threads_for_sha1, &threads);
            if (current_bitmap == NULL) {
                deallocate_allocatable_blocks(fd, addrs, size - nb_blocks_to_find);
                free(addrs);
                return NULL;
            }
            byte_idx = 0; // L'octet reviens à 0
            bit_idx = 0;  // Le bit reviens à 0
        }
        if ((current_bitmap->data.blocks[byte_idx] & (1 << (7 - bit_idx))) > 0) { // Si le bloc est libre
            if (threads != NULL) {
                cleanup_threads(threads, nb_threads_for_sha1);
                threads = NULL;
            }
            if (initialize_allocatable_block(fd, type_blocks[size - nb_blocks_to_find], i, nb_threads_for_sha1,
                                             nb_bitmaps, nb_inodes, current_bitmap, byte_idx,
                                             bit_idx) != EXIT_SUCCESS) { // On initialise le block dans le type donné
                deallocate_allocatable_blocks(fd, addrs, size - nb_blocks_to_find);
                cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap);
                free(addrs);
            }
            was_modified = true;
            addrs[size - nb_blocks_to_find] = 1 + nb_bitmaps + nb_inodes + i; // On donne l'adresse
            nb_blocks_to_find--;
            if (nb_blocks_to_find == 0) {
                get_hash_of(&current_bitmap->data, EFFECTIVE_BLOCK_SIZE,
                            current_bitmap->info.hash); // On change le hash juste à la fin
                cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap);
                return addrs; // On renvoie l'adresse
            }
        }
        bit_idx++;                 // On passe au prochain bit
        if (bit_idx == CHAR_BIT) { // Si on a dépassé l'octet courant
            byte_idx++;            // On passe à l'octet suivant
            bit_idx = 0;
        }
    }
    // On a pas trouvé de bloc d'inode libre
    if (threads != NULL) {
        cleanup_threads(threads, nb_threads_for_sha1);
    }
    deallocate_allocatable_blocks(fd, addrs, size - nb_blocks_to_find);
    free(addrs);
    cleanup_bitmap_block(fd, current_bitmap, num_current_bitmap);
    perror("No available blocks find");
    return NULL;
}

int *allocate_allocatable_block_list(int fd, size_t size, BLOCK_TYPE *block_types) {
    int *res = NULL;
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;

    // On récupère d'abord les informations du superblock
    struct super_block *sp = load_super_block(fd, false, nb_threads_for_sha1, &threads);
    if (sp == NULL) {
        return res;
    }

    if (sp->data.nb_l < size || size == 0) { // Si il y a déjà trop de blocs alloués
        fprintf(stderr, "Cannot allocate more than %d block on your system.\n", sp->data.nb_a);
        cleanup_threads(threads, nb_threads_for_sha1);
        goto cleanup;
    }
    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_a - sp->data.nb_i;
    size_t nb_inodes = sp->data.nb_i;
    size_t nb_allocatable = sp->data.nb_a;
    int *addr = allocate_free_allocatable_blocks(fd, size, block_types, nb_bitmaps, nb_inodes,
                                                 nb_allocatable); // On alloue les blocs en récupérant les adresses
    cleanup_threads(threads, nb_threads_for_sha1);
    if (addr == NULL) { // Le bloc n'a pas été alloué
        goto cleanup;
    }
    sp->data.nb_l -= size; // On diminue le nombre de blocks libres
    get_hash_of(&sp->data, EFFECTIVE_BLOCK_SIZE, sp->info.hash);

    res = addr;

cleanup:
    cleanup_super_block(fd, sp);
    return res;
}
