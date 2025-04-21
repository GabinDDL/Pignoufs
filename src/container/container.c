#include "container.h"
#include <sys/mman.h>

/**
 * Arguments de threads qui représente une rangée de blocs
 */
struct block_range_thread_arg {
    struct block *blocks;
    size_t start;
    size_t end;
};

struct inode_block_with_address {
    struct inode_block *inode;
    int addr;
};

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
    return EXIT_SUCCESS;
}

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

int init_container(char *path, int32_t nb_inodes, int32_t nb_allocatable) {
    if (nb_inodes < 0 || nb_allocatable < 0) {
        fprintf(stderr, "Values of inodes or allocatable should not be negatives\n");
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

    lock_block_range(fd, false, 0, nb_blocks);

    if (init_container_blocks(fd, nb_blocks, nb_bitmaps, nb_inodes, nb_allocatable) == EXIT_FAILURE) {
        goto cleanup;
    }
    unlock_block_range(fd, 0, nb_blocks);

    close(fd);
    return EXIT_SUCCESS;

cleanup:
    close(fd);
    return EXIT_FAILURE;
}

/**
 * Fonction de thread qui pour une rangée vérifie si des blocs sont corrompus
 */
void *verify_sha1_range(void *arg) {
    struct block_range_thread_arg *thread_arg = arg;

    for (size_t i = thread_arg->start; i < thread_arg->end; i++) { // On parcourt la rangée de blocs
        verify_sha1(&(thread_arg->blocks[i]));                     // On vérifie le SHA1 pour le bloc de la rangée
    }
    free(arg);
    pthread_exit((void *)EXIT_SUCCESS);
}

void *update_sha1_range(void *arg) {
    struct block_range_thread_arg *thread_arg = arg;

    for (size_t i = thread_arg->start; i < thread_arg->end; i++) { // On parcourt la rangée de blocs
        update_sha1(&(thread_arg->blocks[i]));                     // On vérifie le SHA1 pour le bloc de la rangée
    }
    free(arg);
    pthread_exit((void *)EXIT_SUCCESS);
}

/**
 * Renvoie la liste allouées des threads de longueur nb_threads qui vérifient si la rangée de
 * blocks données en arguments est corrompus
 */
pthread_t *verify_sha1_for_a_bloc_range(struct block *blcks, size_t nb_blocks, size_t nb_threads) {
    pthread_t *threads = malloc(sizeof(pthread_t) * nb_threads); // Threads à renvoyer pour attendre à la fin
    size_t nb_blocks_for_thread = nb_blocks / nb_threads;        // Blocs par threads
    size_t remainder = nb_blocks % nb_threads;                   // Blocs restants

    for (int i = 0; i < nb_threads; i++) {
        // On initialise les variables de rangées
        struct block_range_thread_arg *arg;
        arg = malloc(sizeof(struct block_range_thread_arg));
        arg->blocks = blcks;
        arg->start = i * nb_blocks_for_thread;
        arg->end = arg->start + nb_blocks_for_thread;
        if (i == NB_THREAD_CAN_USE - 1) { // Si c'est le dernier, on vérifie les blocs restants
            arg->end += remainder;
        }
        if (pthread_create(&threads[i], NULL, verify_sha1_range, arg) != 0) {
            free(threads);
            return NULL;
        }
    }
    return threads;
}

/**
 * Renvoie la liste allouées des threads de longueur nb_threads qui actualise les sha1 de la rangée de
 * blocks données en arguments
 */
pthread_t *update_sha1_for_a_bloc_range(struct block *blcks, size_t nb_blocks, size_t nb_threads) {
    pthread_t *threads = malloc(sizeof(pthread_t) * nb_threads); // Threads à renvoyer pour attendre à la fin
    size_t nb_blocks_for_thread = nb_blocks / nb_threads;        // Blocs par threads
    size_t remainder = nb_blocks % nb_threads;                   // Blocs restants

    for (int i = 0; i < nb_threads; i++) {
        // On initialise les variables de rangées
        struct block_range_thread_arg *arg;
        arg = malloc(sizeof(struct block_range_thread_arg));
        arg->blocks = blcks;
        arg->start = i * nb_blocks_for_thread;
        arg->end = arg->start + nb_blocks_for_thread;
        if (i == NB_THREAD_CAN_USE - 1) { // Si c'est le dernier, on vérifie les blocs restants
            arg->end += remainder;
        }
        if (pthread_create(&threads[i], NULL, verify_sha1_range, arg) != 0) {
            free(threads);
            return NULL;
        }
    }
    return threads;
}

/**
 * Renvoie le descripteur du conteneur ouvert en lecture
 */
int open_container_to_read(char *path) {
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("Error while opening the container");
        return -1;
    }
    return fd;
}

/**
 * Renvoie le descripteur du conteneur ouvert en lecture et en écriture
 */
int open_container_to_read_write(char *path) {
    int fd = open(path, O_RDWR);
    if (fd == -1) {
        perror("Error while opening the container");
        return -1;
    }
    return fd;
}

/**
 * Fonction de thread pour initialiser les sémaphores d'écriture pour une rangée de blocs
 */
void *init_blocks_lock_semaphore_range(void *arg) {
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
void *destroy_blocks_lock_semaphore_range(void *arg) {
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
int manage_blocks_lock_semaphores(int fd, size_t place, int32_t nb_blocks, bool init) {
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

int manage_container_mount(char *path, bool mount) {
    int fd = open_container_to_read_write(path); // On ouvre le conteneur
    if (fd == -1) {
        return EXIT_FAILURE;
    }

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

/**
 * Cleanup les threads de vérification en attendant leur terminaison avant
 */
void cleanup_threads(pthread_t *threads, unsigned nb) {
    for (unsigned i = 0; i < nb; i++) {
        pthread_join(threads[i], NULL);
    }
    free(threads);
}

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
struct bitmap_block *load_bitmap_block(int fd, size_t index, unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    struct bitmap_block *bitmap =
        mmap(NULL, block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (1 + index) * block_size);
    if (bitmap == MAP_FAILED) {
        fprintf(stderr, "Error while projecting bitmap block.\n");
        return NULL;
    }
    lock_block_range(fd, false, 1 + index, 1);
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
struct inode_block *load_inode_block(int fd, size_t index, size_t nb_bitmaps, unsigned nb_threads,
                                     pthread_t **threads) {
    size_t block_size = get_block_size();
    struct inode_block *inode =
        mmap(NULL, block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (1 + nb_bitmaps + index) * block_size);
    if (inode == MAP_FAILED) {
        fprintf(stderr, "Error while projecting inode block.\n");
        return NULL;
    }
    lock_block_range(fd, false, 1 + nb_bitmaps + index, 1);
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
struct super_block *load_super_block(int fd, unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    struct super_block *sp = mmap(NULL, block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (sp == MAP_FAILED) {
        fprintf(stderr, "Error while projecting super block.\n");
        return NULL;
    }
    lock_block_range(fd, false, 0, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)sp, 1, nb_threads);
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
struct allocatable_block *load_allocatable_block(int fd, size_t idx, size_t nb_bitmaps, size_t nb_inodes,
                                                 unsigned nb_threads, pthread_t **threads) {
    size_t block_size = get_block_size();
    size_t addr = 1 + nb_bitmaps + nb_inodes + idx;
    struct allocatable_block *b = mmap(NULL, block_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, addr * block_size);
    if (b == MAP_FAILED) {
        fprintf(stderr, "Error while projecting block.\n");
        return NULL;
    }
    lock_block_range(fd, false, addr, 1);
    *threads = verify_sha1_for_a_bloc_range((struct block *)b, 1, nb_threads);
    return b;
}

/**
 * Renvoie si il existe, l'inode du ficher de nom "name" en parcourant les inodes
 * et renvoie cet inode avec son adresse, et lock en lecture ou en écriture sur
 * les 2 systèmes de lock en fonction de to_read
 *
 * Le superblock doit être lock en lecture au moins pour être sûr que le nombre de fichier
 * ne change pas entre temps
 */
struct inode_block_with_address *get_inode_block(int fd, const char *name, size_t nb_bitmaps, size_t nb_inodes,
                                                 size_t nbf, bool to_read) {
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;

    int nb_file_remaining = nbf; // Nombre de fichiers à visiter restant
    for (size_t i = 0; i < nb_inodes && nb_file_remaining > 0; i++) {
        int addr = 1 + nb_bitmaps + i; // Adresse de l'inode courant

        struct inode_block *inode = load_inode_block(fd, i, nb_bitmaps, nb_threads_for_sha1,
                                                     &threads); // On load l'inode pour rechercher le fichier
        if (inode == NULL) {
            return NULL;
        }
        if (is_existing_file(inode)) {                 // Si c'est un fichier existant
            if (strcmp(name, inode->data.name) == 0) { // Si le fichier a le même nom
                struct inode_block_with_address *res = malloc(sizeof(struct inode_block_with_address));
                res->addr = addr;
                res->inode = inode;
                cleanup_threads(threads, nb_threads_for_sha1); // On cleanup les threads de vérification
                if (!to_read) {
                    unlock_block_range(fd, addr, 1);      //  On doit delock une première fois en lecture
                    lock_block_range(fd, false, addr, 1); // Pour le relock en écriture
                    wait_write(inode);                    // On lock en écriture pour le fichier lui même
                } else {
                    wait_read(inode); // On lock en lecture pour le fichier
                }
                return res;
            }
            nb_file_remaining--; // On ne veut chercher que les fichiers existants
        }
        cleanup_threads(threads, nb_threads_for_sha1); // On cleanup tout
        cleanup_inode_block(fd, inode, i, nb_bitmaps);
    }
    return NULL; // On renvoie NULL si le fichier n'a pas été trouvé
}

/**
 * Désalloue l'inode de l'adresse donné de la bitmap et l'initialise en tant que fichier
 */
int deallocate_allocated_inode(int fd, struct inode_block_with_address *inodewa, size_t nb_bitmaps, size_t nb_inodes) {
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

    struct bitmap_block *bitmap = load_bitmap_block(fd, idx_bitmap, nb_threads_for_sha1, &threads);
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

int deallocate_inode_block(int fd, const char *name) {
    int res = EXIT_FAILURE;
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;
    // On récupère d'abord les informations du superblock
    struct super_block *sp = load_super_block(fd, nb_threads_for_sha1, &threads);
    if (sp == NULL) {
        return res;
    }

    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_i - sp->data.nb_a;
    size_t nb_inodes = sp->data.nb_i;
    size_t nb_files = sp->data.nb_f;
    struct inode_block_with_address *inodewa = get_inode_block(fd, name, nb_bitmaps, nb_inodes, nb_files, false);

    if (inodewa == NULL || !is_existing_file(inodewa->inode) ||
        strcmp(inodewa->inode->data.name, name) != 0) { // Le fichier n'existe pas ou a été modifié entre temps
        perror("Cannot deallocate non existing file");
        cleanup_threads(threads, nb_threads_for_sha1);
        goto cleanup;
    }

    if (deallocate_allocated_inode(fd, inodewa, nb_bitmaps, nb_inodes) == EXIT_FAILURE) { // On désalloue l'inode
        cleanup_threads(threads, nb_threads_for_sha1);
        goto cleanup;
    }
    cleanup_threads(threads, nb_threads_for_sha1);
    sp->data.nb_f--; // On a un fichier en moins
    get_hash_of(&sp->data, EFFECTIVE_BLOCK_SIZE, sp->info.hash);
    res = EXIT_SUCCESS;

cleanup:
    if (inodewa != NULL) {
        signal_write(inodewa->inode);
        cleanup_inode_block(fd, inodewa->inode, inodewa->addr - 1 - nb_bitmaps, nb_bitmaps);
        free(inodewa);
    }
    cleanup_super_block(fd, sp);
    return res;
}

/**
 * On initialise l'inode l'adresse addr avec comme nom name et comme flags flags, en vérifiant son
 * block et en occupant son index de bitmap
 */
int initialize_inode(int fd, size_t idx_inode, const char *name, uint32_t flags, unsigned nb_threads_for_sha1,
                     size_t nb_bitmaps, struct bitmap_block *bitmap, size_t byte_idx, size_t bit_idx) {
    pthread_t *threads = NULL;
    struct inode_block *file =
        load_inode_block(fd, idx_inode, nb_bitmaps, nb_threads_for_sha1, &threads); // On load l'inode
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

int allocate_free_inode(int fd, const char *name, size_t nb_bitmaps, size_t nb_inodes) {
    size_t nb_blocks_per_bitmap = get_nb_blocks_per_bitmap(); // Nombre de blocs par bitmap
    size_t num_current_bitmap =
        (1 + nb_bitmaps) / nb_blocks_per_bitmap; // Numéro du bitmap courant et initialisé au premier bitmap à visiter
    size_t current_byte = ((1 + nb_bitmaps) % nb_blocks_per_bitmap) / CHAR_BIT; // Numéro de l'octet courant
    size_t current_bit = ((1 + nb_bitmaps) % nb_blocks_per_bitmap) % CHAR_BIT;  // Numéro du bit courant

    unsigned nb_threads_for_sha1 = 1; // Nombre de threads pour les vérifications
    pthread_t *threads = NULL;        // Threads de vérification des bitmaps
    struct bitmap_block *current_bitmap =
        load_bitmap_block(fd, num_current_bitmap, nb_threads_for_sha1, &threads); // Load du bitmap courant initial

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
            current_bitmap =
                load_bitmap_block(fd, num_current_bitmap, nb_threads_for_sha1, &threads); // On load ce nouveau bitmap
            if (current_bitmap == NULL) {                                                 // Erreur lors du load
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

int allocate_inode_block(int fd, const char *name) {
    int res = -1;
    unsigned nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;

    // On récupère d'abord les informations du superblock
    struct super_block *sp = load_super_block(fd, nb_threads_for_sha1, &threads);
    if (sp == NULL) {
        return -1;
    }

    if (sp->data.nb_i <= sp->data.nb_f) { // Si il y a déjà trop de fichiers alloués
        fprintf(stderr, "Cannot allocate more than %d file on your system.\n", sp->data.nb_i);
        cleanup_threads(threads, nb_threads_for_sha1);
        goto cleanup;
    }
    size_t nb_bitmaps = sp->data.nb_b - 1 - sp->data.nb_a - sp->data.nb_i;
    size_t nb_inodes = sp->data.nb_i;

    int addr = allocate_free_inode(fd, name, nb_bitmaps, nb_inodes); // On essaye d'allouer une adresse d'inode
    cleanup_threads(threads, nb_threads_for_sha1);                   // On attend la fin des threads de vérification
    if (addr == -1) {                                                // Le bloc n'a pas été alloué
        goto cleanup;
    }
    sp->data.nb_f += 1; // On augment le nombre de fichier alloués
    get_hash_of(&sp->data, EFFECTIVE_BLOCK_SIZE, sp->info.hash);

    res = addr;

cleanup: // Cleanup partie
    cleanup_super_block(fd, sp);
    return res;
}

/**
 * Set le bloc allouable en désalloué en le vérifiant en même temps
 */
int set_deallocated_allocatable_block(int fd, size_t idx, size_t nb_threads_for_sha1, size_t nb_bitmaps,
                                      size_t nb_inodes, struct bitmap_block *bitmap, size_t byte_num, size_t bit_num) {
    pthread_t *threads = NULL;
    struct allocatable_block *b = load_allocatable_block(fd, idx, nb_bitmaps, nb_inodes, nb_threads_for_sha1, &threads);
    cleanup_threads(threads, nb_threads_for_sha1);
    set_dealloc_allocatable_block(b);
    bitmap->data.blocks[byte_num] = bitmap->data.blocks[byte_num] | (1 << (7 - bit_num)); // On désalloue le block
    cleanup_allocatable_block(fd, b, idx, nb_bitmaps, nb_inodes);
    return EXIT_SUCCESS;
}

/**
 * Désalloue le plus possible de blocs de la liste et renvoie le nombre de blocs de nouveau libre
 */
int deallocate_allocated_allocatable_blocks(int fd, int *block_addrs, size_t size, size_t nb_bitmaps, size_t nb_inodes,
                                            size_t nb_allocatable) {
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
            current_bitmap = load_bitmap_block(fd, num_bitmap, nb_threads_for_sha1, &threads);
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
    struct super_block *sp = load_super_block(fd, nb_threads_for_sha1, &threads);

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

cleanup:
    cleanup_super_block(fd, sp);
    return res;
}

/**
 * On initialise le block allouable d'adresse addr avec comme type type_block, en vérifiant son
 * block et en occupant son index de bitmap
 */
int initialize_allocatable_block(int fd, BLOCK_TYPE type_block, size_t idx_block, unsigned nb_threads_for_sha1,
                                 size_t nb_bitmaps, size_t nb_inodes, struct bitmap_block *bitmap, size_t byte_idx,
                                 size_t bit_idx) {
    pthread_t *threads = NULL;
    struct allocatable_block *b =
        load_allocatable_block(fd, idx_block, nb_bitmaps, nb_inodes, nb_threads_for_sha1, &threads);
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
int *allocate_free_allocatable_blocks(int fd, size_t size, BLOCK_TYPE *type_blocks, size_t nb_bitmaps, size_t nb_inodes,
                                      size_t nb_allocatable) {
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

    struct bitmap_block *current_bitmap =
        load_bitmap_block(fd, num_current_bitmap, nb_threads_for_sha1, &threads); // On load le premier bitmap courant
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
            current_bitmap = load_bitmap_block(fd, num_current_bitmap, nb_threads_for_sha1, &threads);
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
    struct super_block *sp = load_super_block(fd, nb_threads_for_sha1, &threads);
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
