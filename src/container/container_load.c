#include "container_load.h"

/**
 * Cleanup le load du bitmap block donné
 */
void cleanup_bitmap_block(int fd, struct bitmap_block *bitmap, size_t block_index) {
    unlock_block_range(fd, 1 + block_index, 1);
    munmap(bitmap, get_block_size());
}

/**
 * Load le bitmap avec son index en le vérifiant en changeant threads par son thread de vérification
 */
struct bitmap_block *load_bitmap_block(int fd, size_t index, bool to_read, unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    struct bitmap_block *bitmap =
        mmap(NULL, block_size, get_prot_for_read_write(to_read), MAP_SHARED, fd, (1 + index) * block_size);
    if (bitmap == MAP_FAILED) {
        fprintf(stderr, "Error while projecting bitmap block.\n");
        return NULL;
    }
    lock_block_range(fd, to_read, 1 + index, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)bitmap, 1, nb_threads);
    return bitmap;
}

/**
 * Cleanup le load de l'inode block donné
 */
void cleanup_inode_block(int fd, struct inode_block *inode, size_t block_index, size_t nb_bitmaps) {
    unlock_block_range(fd, 1 + nb_bitmaps + block_index, 1);
    munmap(inode, get_block_size());
}

/**
 * Load l'inode avec son index en le vérifiant en changeant threads par son thread de vérification
 */
struct inode_block *load_inode_block(int fd, size_t index, bool to_read, size_t nb_bitmaps, unsigned nb_threads,
                                     pthread_t **threads) {
    size_t block_size = get_block_size();
    struct inode_block *inode =
        mmap(NULL, block_size, get_prot_for_read_write(to_read), MAP_SHARED, fd, (1 + nb_bitmaps + index) * block_size);
    if (inode == MAP_FAILED) {
        fprintf(stderr, "Error while projecting inode block.\n");
        return NULL;
    }
    lock_block_range(fd, to_read, 1 + nb_bitmaps + index, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)inode, 1, nb_threads);
    return inode;
}

/**
 * Cleanup le load de l'inode block donné
 */
void cleanup_super_block(int fd, struct super_block *sp) {
    unlock_block_range(fd, 0, 1);
    munmap(sp, get_block_size());
}

/**
 * Load le superblock en le vérifiant en changeant threads par son thread de vérification
 */
struct super_block *load_super_block(int fd, bool to_read, unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    struct super_block *sp = mmap(NULL, block_size, get_prot_for_read_write(to_read), MAP_SHARED, fd, 0);
    if (sp == MAP_FAILED) {
        fprintf(stderr, "Error while projecting super block.\n");
        return NULL;
    }
    lock_block_range(fd, to_read, 0, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)sp, 1, nb_threads);
    return sp;
}

struct super_block *get_super_block_to_read(int fd) {
    pthread_t *threads = NULL;
    size_t nb_threads = 1;
    struct super_block *sp = load_super_block(fd, true, nb_threads, &threads);
    cleanup_threads(threads, nb_threads);
    return sp;
}

/**
 * Cleanup le load du block allouable donné
 */

void cleanup_allocatable_block(int fd, struct allocatable_block *b, size_t idx, size_t nb_bitmaps, size_t nb_inodes) {
    size_t addr = 1 + nb_bitmaps + nb_inodes + idx;
    unlock_block_range(fd, addr, 1);
    munmap(b, get_block_size());
}

/**
 * Load le block allouable avec son index en le vérifiant en changeant threads par son thread de vérification
 */
struct allocatable_block *load_allocatable_block(int fd, size_t idx, bool to_read, size_t nb_bitmaps, size_t nb_inodes,
                                                 unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    size_t addr = 1 + nb_bitmaps + nb_inodes + idx;
    struct allocatable_block *b =
        mmap(NULL, block_size, get_prot_for_read_write(to_read), MAP_SHARED, fd, addr * block_size);
    if (b == MAP_FAILED) {
        fprintf(stderr, "Error while projecting block.\n");
        return NULL;
    }
    lock_block_range(fd, to_read, addr, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)b, 1, nb_threads);
    return b;
}

/**
 * Cleanup le load du block donné
 */
void cleanup_block(int fd, struct block *b, size_t addr) {
    unlock_block_range(fd, addr, 1);
    munmap(b, get_block_size());
}

/**
 * Load le block avec son adresse en le vérifiant en changeant threads par son thread de vérification
 */
struct block *load_block(int fd, size_t addr, bool to_read, unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    struct block *b = mmap(NULL, block_size, get_prot_for_read_write(to_read), MAP_SHARED, fd, addr * block_size);
    if (b == MAP_FAILED) {
        fprintf(stderr, "Error while projecting block.\n");
        return NULL;
    }
    lock_block_range(fd, false, addr, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)b, 1, nb_threads);
    return b;
}

void cleanup_inode_block_with_address(int fd, struct inode_block_with_address *inodewa) {
    if (inodewa->is_block_locked) {               // Si un block a été lock
        unlock_block_range(fd, inodewa->addr, 1); // L'unlock
    }
    if (inodewa->is_file_locked) {
        lock_block_range(fd, false, inodewa->addr, 1); // On lock en écriture pour le changement de flag
        if (inodewa->is_read) {
            signal_read(inodewa->inode);
            inodewa->inode->data.last_access_date = time(NULL);
            change_lock_to_read(inodewa->inode, false);
        } else {
            signal_write(inodewa->inode);
            inodewa->inode->data.last_modification_date = time(NULL);
            change_lock_to_write(inodewa->inode, false);
        }
        unlock_block_range(fd, inodewa->addr, 1); // On unlock après le changement de flag
    }
    munmap(inodewa->inode, get_block_size());
    free(inodewa);
}

struct inode_block_with_address *get_inode_block(int fd, const char *name, struct super_block *sp, bool to_read,
                                                 bool lock_blocks, bool lock_file) {
    if (!is_system_name_file(name)) {
        return NULL;
    }
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;

    unsigned nb_bitmaps = sp->data.nb_b - (1 + sp->data.nb_a + sp->data.nb_i); // Nombre de bitmaps

    int nb_file_remaining = sp->data.nb_f; // Nombre de fichiers à visiter restant
    for (size_t i = 0; i < sp->data.nb_i && nb_file_remaining > 0; i++) {
        int addr = 1 + nb_bitmaps + i; // Adresse de l'inode courant
        struct inode_block *inode = load_inode_block(fd, i, false, nb_bitmaps, nb_threads_for_sha1, &threads);
        if (inode == NULL) {
            return NULL;
        }
        if (is_existing_file(inode)) {            // Si c'est un fichier existant
            if (is_same_name_file(inode, name)) { // Si le fichier a le même nom
                if (lock_file && to_read && !have_right_to_read(inode)) {
                    fprintf(stderr, "There is not the right to read this file\n");
                    cleanup_threads(threads, nb_threads_for_sha1); // On cleanup tout
                    cleanup_inode_block(fd, inode, i, nb_bitmaps);
                    return NULL;
                } else if (lock_file && !to_read && !have_right_to_write(inode)) {
                    fprintf(stderr, "There is not the right to write in this file\n");
                    cleanup_threads(threads, nb_threads_for_sha1); // On cleanup tout
                    cleanup_inode_block(fd, inode, i, nb_bitmaps);
                    return NULL;
                }
                struct inode_block_with_address *res = malloc(sizeof(struct inode_block_with_address));
                if (res == NULL) {
                    fprintf(stderr, "Error when allocating inode block address\n");
                    cleanup_threads(threads, nb_threads_for_sha1); // On cleanup tout
                    cleanup_inode_block(fd, inode, i, nb_bitmaps);
                    return NULL;
                }
                res->addr = addr;
                res->inode = inode;
                res->is_read = to_read;
                res->is_block_locked = lock_blocks;
                res->is_file_locked = lock_file;

                cleanup_threads(threads, nb_threads_for_sha1); // On cleanup les threads de vérification

                if (lock_file) {
                    unlock_block_range(fd, 0, 1); // On unlock les blocs avant d'attendre un potentiel verrou
                    unlock_block_range(fd, addr, 1);
                    if (!to_read) {
                        wait_write(inode); // On lock en écriture pour le fichier lui même
                    } else {
                        wait_read(inode); // On lock en lecture pour le fichier
                    }
                    lock_block_range(fd, false, addr, 1); // On verrouille pour changer le flag en fonction du lock pris
                    if (!to_read) {
                        change_lock_to_write(inode, true);
                    } else {
                        change_lock_to_read(inode, true);
                    }
                }
                if (!lock_blocks) { // Si on ne voulait de base pas de lock, on le retire
                    unlock_block_range(fd, addr, 1);
                } else {
                    if (to_read) { // Sinon on le change si c'est read, car il est de base sur write
                        unlock_block_range(fd, addr, 1);
                        lock_block_range(fd, true, addr, 1);
                    }
                }
                if (lock_file) {
                    lock_block_range(fd, to_read, 0, 1); // On relock le superbloc
                }
                if (!is_existing_file(inode) || !is_same_name_file(inode, name)) {
                    fprintf(stderr, "The file was modified before relocking it\n");
                    cleanup_threads(threads, nb_threads_for_sha1); // On cleanup tout
                    cleanup_inode_block_with_address(fd, res);
                    return NULL;
                }
                return res;
            }
            nb_file_remaining--; // On ne veut chercher que les fichiers existants
        }
        cleanup_threads(threads, nb_threads_for_sha1); // On cleanup tout
        cleanup_inode_block(fd, inode, i, nb_bitmaps);
    }
    errno = ENOENT; // On change l'errno
    return NULL;    // On renvoie NULL si le fichier n'a pas été trouvé
}

struct block *load_nb_first_blocks(int fd, unsigned nb_blocks) {
    size_t block_size = get_block_size();
    struct block *blocks = mmap(NULL, nb_blocks * block_size, PROT_READ, MAP_SHARED, fd, 0);

    if (blocks == MAP_FAILED) {
        fprintf(stderr, "Problem while loading blocks\n");
        return NULL;
    }
    lock_block_range(fd, true, 0, nb_blocks);
    return blocks;
}

void cleanup_nb_first_blocks(int fd, struct block *blocks, unsigned nb_blocks) {
    size_t block_size = get_block_size();
    munmap(blocks, nb_blocks * block_size);
    unlock_block_range(fd, 0, nb_blocks);
}
