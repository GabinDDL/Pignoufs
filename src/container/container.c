#include "container.h"

/**
 * Arguments de threads qui représente une rangée de blocs
 */
struct block_range_thread_arg {
    struct block *blocks;
    size_t start;
    size_t end;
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
    if (size == 0) {
        return EXIT_SUCCESS;
    }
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
        if (verify_sha1(&(thread_arg->blocks[i])) != EXIT_SUCCESS) // On vérifie le SHA1 pour le bloc de la rangée
        {
            free(arg);
            pthread_exit((void *)EXIT_FAILURE);
        }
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

int open_container_to_read(char *path) {
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        perror("Error while opening the container");
        return -1;
    }
    return fd;
}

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

int manage_container_mount(int fd, bool mount) {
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

/**
 * Renvoie si il existe, l'inode du ficher de nom "name" en parcourant les inodes
 * et renvoie cet inode avec son adresse, et lock en lecture ou en écriture sur
 * les 2 systèmes de lock en fonction de to_read, et en lockant l'inode
 *
 * Le superblock doit être lock en lecture au moins pour être sûr que le nombre de fichier
 * ne change pas entre temps
 */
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

/**
 * Désalloue le block d'inode à l'addresse addr si il est valide dans les bitmaps en diminuant le nombre de fichiers
 * alloués en donnant le nom du fichier et le superblock du conteneur
 */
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
int initialize_inode(int fd, size_t idx_inode, const char *name, uint32_t flags, unsigned nb_threads_for_sha1,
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
int allocate_free_inode(int fd, const char *name, size_t nb_bitmaps, size_t nb_inodes) {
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
int set_deallocated_allocatable_block(int fd, size_t idx, size_t nb_threads_for_sha1, size_t nb_bitmaps,
                                      size_t nb_inodes, struct bitmap_block *bitmap, size_t byte_num, size_t bit_num) {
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
int initialize_allocatable_block(int fd, BLOCK_TYPE type_block, size_t idx_block, unsigned nb_threads_for_sha1,
                                 size_t nb_bitmaps, size_t nb_inodes, struct bitmap_block *bitmap, size_t byte_idx,
                                 size_t bit_idx) {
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

/**
 * Calcule le nombre de block d'un fichier pour une taille donnée
 */
size_t compute_nb_block_data_with_size(size_t size) {
    if (size % EFFECTIVE_BLOCK_SIZE == 0) {
        return size / EFFECTIVE_BLOCK_SIZE;
    }
    return ((size / EFFECTIVE_BLOCK_SIZE) + 1);
}

/**
 * Calcule le nombre de bloc d'indirection simple à ajouter en fonction du nombre courant de blocs de données et du
 * nombre de blocs de données à ajouter
 */
size_t compute_nb_simple_indirection_to_add(size_t current_datas, size_t nb_to_add) {
    size_t before = current_datas <= INODE_NB_ADDRESS
                        ? 0
                        : ((current_datas - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs avant
    size_t after =
        (current_datas + nb_to_add <= INODE_NB_ADDRESS)
            ? 0
            : ((current_datas + nb_to_add - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs après
    return after - before;
}

/**
 * Calcule le nombre totale de blocs à ajouter en remplissant le booleen si un bloc de double indirection doit être
 * ajouté, et le nombre de bloc d'indirection simple à ajouter
 */
size_t compute_nb_blocks_to_allocate(size_t nb_block_data, size_t nb_to_add, bool *has_double_to_add,
                                     size_t *nb_simple) {
    *has_double_to_add = nb_block_data <= INODE_NB_ADDRESS && nb_block_data + nb_to_add > INODE_NB_ADDRESS;
    *nb_simple = compute_nb_simple_indirection_to_add(nb_block_data, nb_to_add);
    return (*has_double_to_add ? 1 : 0) + *nb_simple + nb_to_add;
}

/**
 * Renvoie la liste des types de blocs à ajouter
 */
BLOCK_TYPE *get_block_types(size_t nb_datas, bool has_double_to_add, size_t nb_simple) {
    BLOCK_TYPE *types = malloc(sizeof(BLOCK_TYPE) * ((has_double_to_add ? 1 : 0) + nb_simple + nb_datas));
    if (types == NULL) {
        perror("Error when malloc block types");
        return NULL;
    }

    unsigned idx_type = 0;
    if (has_double_to_add) {
        types[idx_type] = DoubleIndirection;
        idx_type++;
    }
    for (unsigned i = 0; i < nb_simple; i++) {
        types[idx_type] = SimpleIndirection;
        idx_type++;
    }
    for (unsigned i = 0; i < nb_datas; i++) {
        types[idx_type] = Data;
        idx_type++;
    }
    return types;
}

/**
 * Ecrit les adresses de blocs d'indirection simple dans le double
 */
int write_simple_indirection_blocks_into_double(int fd, struct inode_block *inode, int *addr_blocks,
                                                size_t nb_threads_for_sha1, size_t offset, size_t nb_simple,
                                                size_t nb_block_data) {
    pthread_t *threads = NULL;
    // On load le bloc de double indirection du fichier
    struct address_block *double_block = (struct address_block *)load_block(fd, inode->data.double_interaction_block_nb,
                                                                            false, nb_threads_for_sha1, &threads);
    if (double_block == NULL) {
        return EXIT_FAILURE;
    }

    // On calcule l'index de où commencer dans le bloc d'indirection double
    size_t base_index =
        (nb_block_data <= INODE_NB_ADDRESS) ? 0 : ((nb_block_data - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1;

    cleanup_threads(threads, nb_threads_for_sha1);
    for (unsigned i = 0; i < nb_simple; i++) {
        double_block->address[base_index + i] = addr_blocks[offset + i]; // On remplit les adresses
    }

    get_hash_of(double_block->address, EFFECTIVE_BLOCK_SIZE, double_block->info.hash);        // On change le hash
    cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb); // On cleanup le bloc
    return EXIT_SUCCESS;
}

/**
 * Ecrit les adresses de blocs de données direct de l'inode jusqu'au maximum possible
 */
size_t write_inode_direct_data_blocks(struct inode_block *inode, int *addr_blocks, size_t nb_block_data,
                                      size_t nb_datas_to_add, size_t offset) {
    unsigned nb_data_added = 0;

    // On s'arrête à la fin ou au maximum que peut contenir l'inode
    for (unsigned i = nb_block_data; i < MIN(INODE_NB_ADDRESS, nb_block_data + nb_datas_to_add); i++) {
        inode->data.addresses[i] = addr_blocks[offset + nb_data_added];
        nb_data_added++;
    }

    if (nb_data_added > 0) { // On change que si l'inode à changé
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
    }
    return nb_data_added;
}

/**
 * Ecrit les adresses des blocs de données dans les simples
 */
int write_data_blocks_into_simples(int fd, struct inode_block *inode, int *addr_blocks, size_t nb_threads_for_sha1,
                                   size_t offset, size_t nb_to_add, size_t nb_data_added, size_t nb_block_data) {
    pthread_t *threads;
    struct address_block *double_block = (struct address_block *)load_block(
        fd, inode->data.double_interaction_block_nb, true, nb_threads_for_sha1,
        &threads); // On load le double block en lecture pour accéder aux blocs simples
    if (double_block == NULL) {
        return EXIT_FAILURE;
    }

    size_t num_simple =
        (nb_block_data + nb_data_added - INODE_NB_ADDRESS) / ADDRESS_BLOCK_LEN; // Numéro courant du bloc simple
    size_t num_data =
        (nb_block_data + nb_data_added - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN; // Numéro courant du bloc de données

    pthread_t *threads_simple = NULL;
    struct address_block *simple_block =
        (struct address_block *)load_block(fd, double_block->address[num_simple], false, nb_threads_for_sha1,
                                           &threads_simple); // On load le bloc simple courant
    if (simple_block == NULL) {
        cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb);
        return EXIT_FAILURE;
    }

    for (unsigned i = 0; i < nb_to_add - nb_data_added; i++) { // Pour le reste de blocs de données à ajouter
        if (i > 0 && num_data % ADDRESS_BLOCK_LEN == 0) {      // Si on doit passer à un nouveau bloc simple
            get_hash_of(simple_block->address, EFFECTIVE_BLOCK_SIZE, simple_block->info.hash);
            cleanup_block(fd, (struct block *)simple_block, double_block->address[num_simple]); // On cleanup l'ancien
            num_simple++; // On change le numéro de simple au prochain
            num_data = 0; // On remet le nombre de donnée à 0
            simple_block = (struct address_block *)load_block(fd, double_block->address[num_simple], false,
                                                              nb_threads_for_sha1, &threads_simple);
            if (simple_block == NULL) {
                cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb);
                return false;
            }
        }
        if (threads_simple != NULL) { // On cleanup les threads de vérification
            cleanup_threads(threads_simple, nb_threads_for_sha1);
            threads_simple = NULL;
        }
        simple_block->address[num_data] =
            addr_blocks[offset + nb_data_added + i]; // On donne le bonne adresse à son bloc simple
        num_data++;                                  // On passe au prochain bloc de données
    }

    get_hash_of(simple_block->address, EFFECTIVE_BLOCK_SIZE, simple_block->info.hash);

    // On cleanup ce qui ne l'est pas encore
    cleanup_block(fd, (struct block *)simple_block, double_block->address[num_simple]);
    cleanup_threads(threads, nb_threads_for_sha1);
    cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb);
    return EXIT_SUCCESS;
}

/**
 * Ajoute un certain nombre de block de données à un fichier si c'est possible (l'inode doit être lock en écriture)
 * La taille du fichier est mise à la taille minimum du fichier avec ces blocs
 */
int add_nb_block_data_to_file(int fd, struct inode_block *inode, unsigned nb_to_add) {
    if (nb_to_add == 0) {
        return EXIT_SUCCESS;
    }
    int res = EXIT_FAILURE;
    size_t nb_block_data =
        compute_nb_block_data_with_size(inode->data.size); // Calcule du nombre de bloc de données courant
    bool add_double;                                       // Vrai si on doit ajouter un bloc de double indirection
    size_t nb_simple;                                      // Nombre de bloc d'indirection simple à ajouter
    size_t nb_to_alloc =
        compute_nb_blocks_to_allocate(nb_block_data, nb_to_add, &add_double, &nb_simple); // On calcule tout

    BLOCK_TYPE *types = get_block_types(nb_to_add, add_double, nb_simple); // On récupère les types de blocs à ajouter
    if (types == NULL) {
        return EXIT_FAILURE;
    }
    int *addr_blocks = allocate_allocatable_block_list(
        fd, nb_to_alloc, types); // On alloue les blocs de types et on récupère les adresses
    free(types);
    if (addr_blocks == NULL) {
        return EXIT_FAILURE;
    }

    unsigned idx_addrs = 0; // Index de parcours dans le tableau d'adresses
    if (add_double) {       // On ajoute le double si nécessaire
        inode->data.double_interaction_block_nb = addr_blocks[idx_addrs];
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
        idx_addrs++;
    }
    size_t nb_threads_for_sha1 = 1;
    if (nb_simple > 0 && write_simple_indirection_blocks_into_double(
                             fd, inode, addr_blocks, nb_threads_for_sha1, idx_addrs, nb_simple,
                             nb_block_data) == EXIT_FAILURE) { // On écrit les adresses de blocs simple dans les doubles
        goto cleanup;
    }
    idx_addrs += nb_simple; // On incrémente l'index d'adresses avec le nombre d'indirection simple ajoutées

    unsigned nb_data_added = write_inode_direct_data_blocks(
        inode, addr_blocks, nb_block_data, nb_to_add,
        idx_addrs); // On écrit les adresses de blocs de données qui sont direct à l'inode

    if (nb_data_added == nb_to_add) { // Si on a déjà tout ajouté
        res = EXIT_SUCCESS;
        goto cleanup;
    }
    res = write_data_blocks_into_simples(
        fd, inode, addr_blocks, nb_threads_for_sha1, idx_addrs, nb_to_add, nb_data_added,
        nb_block_data); // On écrit les adresses des blocs de données restants dans les blocs d'indirection simple

cleanup:
    if (res == EXIT_SUCCESS) {
        inode->data.size =
            (nb_block_data + nb_to_add - 1) * EFFECTIVE_BLOCK_SIZE + 1; // Taille minimum du fichier à la fin
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
    }
    free(addr_blocks);
    return res;
}

/**
 * Calcule le nombre de bloc d'indirection simple à enlever en fonction du nombre courant de blocs de données et du
 * nombre de blocs de données à enlever
 */
size_t compute_nb_simple_indirection_to_remove(size_t current_datas, size_t nb_to_remove) {
    size_t before = current_datas <= INODE_NB_ADDRESS
                        ? 0
                        : ((current_datas - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs avant
    size_t after =
        (current_datas - nb_to_remove <= INODE_NB_ADDRESS)
            ? 0
            : ((current_datas - nb_to_remove - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs après
    return before - after;
}

/**
 * Calcule le nombre totale de blocs à enlver en remplissant le booleen si un bloc de double indirection doit être
 * enlevé, et le nombre de bloc d'indirection simple à enlever
 */
size_t compute_nb_blocks_to_desallocate(size_t nb_block_data, size_t nb_to_remove, bool *remove_double,
                                        size_t *nb_simple_to_remove) {
    *remove_double = nb_block_data > INODE_NB_ADDRESS && nb_block_data - nb_to_remove <= INODE_NB_ADDRESS;
    *nb_simple_to_remove = compute_nb_simple_indirection_to_remove(nb_block_data, nb_to_remove);
    return (*remove_double ? 1 : 0) + *nb_simple_to_remove + nb_to_remove;
}

/**
 * Enlève les blocs de données restant du dernier bloc simple du fichier, en dimimuant le nombre de blocs
 * de données à enlever et en ajoutant les adresses dans la liste en revois le nouvel index d'adresses
 */
ssize_t remove_remaining_datas_of_simple_block(int fd, struct address_block *double_block, int *addresses,
                                               size_t nb_block_data, size_t nb_simple, size_t nb_simple_to_remove,
                                               size_t *nb_datas_to_remove) {
    size_t idx_addrs = 0;
    size_t nb_threads = 1;
    pthread_t *threads = NULL;

    int block_addr = double_block->address[nb_simple - nb_simple_to_remove - 1]; // Pour retenir l'adresse
    struct address_block *simple_block = (struct address_block *)load_block(
        fd, block_addr, false, nb_threads, &threads); // On load le bloc d'indirection simple
    if (simple_block == NULL) {
        return -1;
    }
    int end = ((nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN == 0 || nb_simple_to_remove > 0)
                  ? ADDRESS_BLOCK_LEN
                  : (nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN; // On calcule là où commence la fin du bloc
    int deb = (*nb_datas_to_remove > end) ? 0 : end - *nb_datas_to_remove;  // On calcule en conséquence le début

    cleanup_threads(threads, nb_threads);

    for (unsigned i = deb; i < end; i++) {               // Pour toutes les adresses à enlever sur ce bloc simple
        addresses[idx_addrs] = simple_block->address[i]; // On retiens l'adresse dans la liste
        idx_addrs++;
        simple_block->address[i] = -1; // On passe l'adresse à -1
        (*nb_datas_to_remove)--;
    }

    get_hash_of(simple_block->address, EFFECTIVE_BLOCK_SIZE, simple_block->info.hash); // On update le hash
    cleanup_block(fd, (struct block *)simple_block, block_addr);                       // On cleanup le bloc

    return idx_addrs;
}

/**
 * Enlève les blocs d'indirections simple et leur données associés du bloc double en changeant en même temps le dernier
 * bloc simple, remplis la liste d'adresse avec les adresses à dealloc et renvoie le nouvel index pour cette même
 * adresse
 */
ssize_t remove_simple_addresses_of_double_block(int fd, struct inode_block *inode, int *addresses, size_t nb_block_data,
                                                size_t nb_simple_to_remove, bool remove_double,
                                                size_t *nb_datas_to_remove) {
    size_t idx_addrs = 0;
    size_t nb_simple =
        ((nb_block_data - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de bloc simple pour le fichier
    size_t double_address =
        inode->data.double_interaction_block_nb; // On retiens l'adresse du bloc d'indirection double
    size_t nb_threads = 1;

    pthread_t *threads = NULL;
    struct address_block *double_block = (struct address_block *)load_block(
        fd, double_address, false, nb_threads, &threads); // On load le bloc d'indirection double
    if (double_block == NULL) {
        return -1;
    }

    if (remove_double) {
        addresses[idx_addrs] = double_address; // On retiens l'adresse pour dealloc le bloc d'indirection double
        idx_addrs++;
        inode->data.double_interaction_block_nb = -1; // On passe l'adresse du bloc d'indirection double de l'inode à -1
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash); // On change le hash
    }

    for (unsigned i = nb_simple - nb_simple_to_remove; i < nb_simple;
         ++i) {                                          // Pour tout les blocs d'indirection simple à enlever
        addresses[idx_addrs] = double_block->address[i]; // On retiens l'adresse à dealloc
        idx_addrs++;
        pthread_t *simple_threads = NULL;

        struct address_block *simple_block = (struct address_block *)load_block(
            fd, double_block->address[i], true, nb_threads, &simple_threads); // On load le  bloc d'indirection simple

        unsigned limit = ADDRESS_BLOCK_LEN;
        if (i == nb_simple - 1 && (nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN !=
                                      0) { // Si le premier bloc d'indirection simple en partant de la fin et qu'il
                                           // n'est pas totalement remplit
            limit = (nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN;
        }

        for (unsigned j = 0; j < limit; ++j) { // Pour tout les blocs de données du bloc d'indirection simple à enlever
            addresses[idx_addrs] = simple_block->address[j]; // On retiens l'adresse du bloc de données
            idx_addrs++;
            (*nb_datas_to_remove)--; // On décrémente le nombre de blocs de données à enlever
        }

        cleanup_threads(simple_threads, nb_threads);
        cleanup_block(fd, (struct block *)simple_block, double_block->address[i]);
        double_block->address[i] = -1; // On enlève l'adresse du bloc d'indirection simple
    }

    cleanup_threads(threads, nb_threads);

    if (nb_simple_to_remove > 0) { // Si on a enlevé des blocs d'indirection simple
        get_hash_of(double_block->address, EFFECTIVE_BLOCK_SIZE,
                    double_block->info.hash); // On update le hash du bloc double
    }

    if (*nb_datas_to_remove > 0 &&
        nb_simple_to_remove <
            nb_simple) { // Si il reste des blocs à enlever et qu'il reste des blocs d'indirection simple
        idx_addrs += remove_remaining_datas_of_simple_block(fd, double_block, addresses + idx_addrs, nb_block_data,
                                                            nb_simple, nb_simple_to_remove, nb_datas_to_remove);
    }

    cleanup_block(fd, (struct block *)double_block, double_address); // On cleanup le bloc double loead
    return idx_addrs;
}

/**
 * Enlève les blocs d'adresses de l'inode directement, en donnant les adresses dans la liste d'adresses
 * et en revoyant le nouveau indice d'index de cette liste
 */
ssize_t remove_inode_direct_addresses(struct inode_block *inode, int *addresses, size_t nb_block_data,
                                      size_t nb_to_remove) {
    size_t idx_addrs = 0;
    size_t end = nb_block_data <= INODE_NB_ADDRESS
                     ? nb_block_data
                     : INODE_NB_ADDRESS; // On calcule la limite des adresses à enlever de l'inode

    for (unsigned i = end - nb_to_remove; i < end; i++) { // Pour toutes les adresses à enlever
        addresses[idx_addrs] = inode->data.addresses[i];  // On la retiens dans la liste
        idx_addrs++;
        inode->data.addresses[i] = -1; // On update l'adresse à -1
    }
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash); // On change le hash
    return idx_addrs;
}

/**
 * Renvoie la liste des adresses de blocs à désallouer
 */
int *get_addresses_to_desallocate(int fd, struct inode_block *inode, size_t nb_block_data, size_t nb_to_remove,
                                  bool remove_double, size_t nb_simple_to_remove, size_t nb_to_desalloc) {
    int *addresses = malloc(sizeof(int) * nb_to_desalloc); // On alloue une liste d'adresses
    if (!addresses) {
        fprintf(stderr, "Error when malloc addresses to desallocate.\n");
        return NULL;
    }
    size_t idx_addrs = 0;                     // Index de l'adresse
    size_t nb_datas_to_remove = nb_to_remove; // Nombre de blocs de données restant à enlever

    if (nb_block_data > INODE_NB_ADDRESS) {
        // On enlève d'abord les blocs d'indirection simple des double, ainsi que leur blocs de données
        ssize_t res = remove_simple_addresses_of_double_block(fd, inode, addresses + idx_addrs, nb_block_data,
                                                              nb_simple_to_remove, remove_double, &nb_datas_to_remove);
        if (res == -1) {
            free(addresses);
            return NULL;
        }
        // On augmente l'index avec le nombre de blocs déjà mis
        idx_addrs += res;
    }
    if (nb_datas_to_remove > 0) {
        // On enlève enfin les blocs données de l'inode directement
        ssize_t res = remove_inode_direct_addresses(inode, addresses + idx_addrs, nb_block_data, nb_datas_to_remove);
        if (res == -1) {
            free(addresses);
            return NULL;
        }
        idx_addrs += res; // On augmente encore l'index
    }
    return addresses;
}

/**
 * Enlève nb bloc de données du fichier donné
 * La taille du fichier est mise au maximum qu'il peut contenir maintenant
 */
int remove_nb_block_data_of_file(int fd, struct inode_block *inode, size_t nb_to_remove) {
    if (nb_to_remove == 0) { // Si rien à enlevé
        return EXIT_SUCCESS;
    }
    size_t nb_block_data =
        compute_nb_block_data_with_size(inode->data.size); // Calcule du nombre de bloc de données courant
    if (nb_block_data < nb_to_remove) { // Si il y a plus de blocs à enlever que de blocs de données
        fprintf(stderr, "Cannot remove more data blocks than the file have.\n");
        return EXIT_FAILURE;
    }
    // On calcule les données nécessaires pour retirer les blocs
    bool remove_double;
    size_t nb_simple_to_remove;
    size_t nb_to_desalloc = compute_nb_blocks_to_desallocate(nb_block_data, nb_to_remove, &remove_double,
                                                             &nb_simple_to_remove); // On calcule tout

    // On récupère les adresses
    int *adresses_to_desalloc = get_addresses_to_desallocate(fd, inode, nb_block_data, nb_to_remove, remove_double,
                                                             nb_simple_to_remove, nb_to_desalloc);
    if (adresses_to_desalloc == NULL) {
        return EXIT_FAILURE;
    }
    qsort(adresses_to_desalloc, nb_to_desalloc, sizeof(int), compare_ints); // On trie les adresses pour les désallouer
    int res = deallocate_allocatable_blocks(fd, adresses_to_desalloc, nb_to_desalloc); // On désalloue les blocs
    free(adresses_to_desalloc);

    inode->data.size =
        (nb_block_data - nb_to_remove) * EFFECTIVE_BLOCK_SIZE; // On augment au nombre maximum de données du bloc
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash); // On change le hash
    return res;
}

/**
 * Crée un nouvel inode du conteneur avec un nom, le verrouille en fonction de to_read et cleanup le superblock
 * quand il a finis avec
 */
struct inode_block_with_address *create_inode_of_container(int fd, const char *name, bool to_read,
                                                           struct super_block *sp) {
    pthread_t *threads = NULL;
    size_t nb_threads_for_sha1 = 1;

    int addr = allocate_inode_block(fd, name, sp); // Récupère l'adresse du nouveau bloc d'inode
    cleanup_super_block(fd, sp);                   // Cleanup le superblock

    if (addr == -1) {
        return NULL;
    }
    struct inode_block *inode =
        (struct inode_block *)load_block(fd, addr, to_read, nb_threads_for_sha1, &threads); // Load l'inode
    if (inode == NULL) {
        return NULL;
    }
    cleanup_threads(threads, nb_threads_for_sha1);
    if (!is_existing_file(inode) || !is_same_name_file(inode, name)) { // Si le fichier à changer entre temps, on arrête
        fprintf(stderr, "The file was modified before waiting it.\n");
        cleanup_block(fd, (struct block *)inode, addr);
        return NULL;
    }
    if (to_read) {                       // Si on veut verrouiller en lecture
        unlock_block_range(fd, addr, 1); // On unlock pour ne pas bloquer lors de l'attente du sémaphore
        wait_read(inode);
        lock_block_range(fd, to_read, addr, 1);                            // On relock en lecture
        if (!is_existing_file(inode) || !is_same_name_file(inode, name)) { // Si le fichier a changé entre temps
            fprintf(stderr, "The file was modified before waiting it.\n");
            cleanup_block(fd, (struct block *)inode, addr);
            return NULL;
        }
    } else {
        unlock_block_range(fd, addr, 1); // On unlock pour ne pas bloquer lors de l'attente du sémaphore
        wait_write(inode);
        lock_block_range(fd, to_read, addr, 1); // On relock en écriture
    }

    struct inode_block_with_address *inodewa =
        malloc(sizeof(struct inode_block_with_address)); // On alloue la structure
    if (inodewa == NULL) {
        fprintf(stderr, "Error when allocating inode with addresss.\n");
        return NULL;
    }
    inodewa->addr = addr;
    inodewa->inode = inode;
    inodewa->is_read = to_read;
    inodewa->is_block_locked = true;
    inodewa->is_file_locked = true;
    return inodewa;
}

struct inode_block_with_address *get_inode_of_container(int fd, const char *name, bool can_create, bool to_read,
                                                        bool lock_blocks, bool lock_file) {
    if (!lock_blocks && can_create) {
        fprintf(stderr, "Cannot create and not locking block\n");
        return NULL;
    }
    size_t nb_threads_for_sha1 = 1;
    pthread_t *threads = NULL;
    struct super_block *sp = load_super_block(fd, !can_create, nb_threads_for_sha1, &threads); // On load le superblock
    if (sp == NULL) {
        return NULL;
    }
    cleanup_threads(threads, nb_threads_for_sha1);
    struct inode_block_with_address *inodewa =
        get_inode_block(fd, name, sp, to_read, lock_blocks, lock_file); // On récupère l'inode si elle existe déjà
    if (inodewa != NULL) {                                              // Il existe déjà
        cleanup_super_block(fd, sp);
        return inodewa;
    }
    if (inodewa == NULL && errno != ENOENT) { // Si il y a eu une erreur autre que le fichier n'existe pas dedans
        fprintf(stderr, "Error when searching the file.\n");
        cleanup_super_block(fd, sp);
        return NULL;
    }
    if (!can_create) { // Si on ne peut pas créer le fichier
        fprintf(stderr, "The file %s doesn't exist in the container.\n", name);
        cleanup_super_block(fd, sp);
        return NULL;
    }
    return create_inode_of_container(fd, name, to_read, sp); // Renvoie la fichier créé
}

/**
 * Retourne les nb dernieres adresses de blocs de données du fichier donné en argument
 */
int *get_nb_last_data_blocks_addresses_of_file(int fd, struct inode_block *inode, size_t nb) {
    size_t nb_datas = compute_nb_block_data_with_size(inode->data.size); // Nombre de blocs de données du fichier
    if (nb_datas < nb) {                                                 // Si il y a moins de blocs que demandé
        fprintf(stderr, "Cannot get more last data blocks than the file have.\n");
        return NULL;
    }
    int *addresses = malloc(sizeof(int) * nb); // On alloue le nombre d'adresses nécessaires
    if (addresses == NULL) {
        fprintf(stderr, "Error when allocating addresses\n");
        return NULL;
    }
    size_t idx_addrs = 0;                // Index de l'adresse
    size_t idx_of_block = nb_datas - nb; // Index du bloc

    for (unsigned i = idx_of_block; i < MIN(INODE_NB_ADDRESS, nb_datas); i++) { // Pour tout les blocs de l'inode
        addresses[idx_addrs] = inode->data.addresses[i];                        // On sauvegarde l'adresse
        idx_of_block++;                                                         // On augmente l'indice de bloc
        idx_addrs++;                                                            // On augmente l'indice d'adresse
    }
    if (idx_addrs == nb) { // Si on a déjà pris tout les blocs
        return addresses;
    }
    pthread_t *threads = NULL;
    size_t nb_threads = 1;

    size_t idx_in_double =
        (idx_of_block - INODE_NB_ADDRESS) / ADDRESS_BLOCK_LEN; // L'index dans le bloc d'indirection double
    struct address_block *double_block =
        (struct address_block *)load_block(fd, inode->data.double_interaction_block_nb, true, nb_threads,
                                           &threads); // On load le bloc d'indirection double
    if (double_block == NULL) {
        goto cleanup;
    }
    cleanup_threads(threads, nb_threads);
    struct address_block *simple_block = NULL; // Bloc d'indirection simple
    for (; idx_addrs < nb; idx_addrs++) {      // Pour toutes les adresses à sauvegarder restantes
        size_t idx_in_simple =
            (idx_of_block - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN; // L'index du bloc d'indirection simple
        if (idx_in_simple == 0 || simple_block == NULL) {          // Si nouveau bloc d'indirection simple à load
            if (simple_block != NULL) {
                // On unload le précédent
                cleanup_threads(threads, nb_threads);
                cleanup_block(fd, (struct block *)simple_block, double_block->address[idx_in_double]);
                idx_in_double++; // On augment l'indice dans le bloc d'indirection double
            }
            simple_block =
                (struct address_block *)load_block(fd, double_block->address[idx_in_double], true, nb_threads,
                                                   &threads); // On reload un nouveau bloc d'indirection simple
        }
        addresses[idx_addrs] = simple_block->address[idx_in_simple]; // On sauvegarde l'adresse voulue
        idx_of_block++;                                              // On incrémente l'index de bloc
    }
    cleanup_threads(threads, nb_threads);
    cleanup_block(fd, (struct block *)simple_block, double_block->address[idx_in_double]);
    return addresses;

cleanup:
    free(addresses);
    return NULL;
}

/**
 * Donne la taille de fichier du descripteur
 */
size_t get_file_size(int fd) {
    struct stat st;
    if (fstat(fd, &st) == -1) {
        perror("fstat");
        return -1;
    }
    return st.st_size;
}

/**
 * Lock le fichier en entier en fonction du type de lock
 */
int lock_whole_file(int fd, short lock_type) {
    size_t size = get_file_size(fd);
    if (size == -1)
        return -1;

    struct flock fl = {
        .l_type = lock_type,
        .l_whence = SEEK_SET,
        .l_start = 0,
        .l_len = 0 // 0 signifie jusqu’à la fin du fichier
    };
    return fcntl(fd, F_SETLKW, &fl);
}

/**
 * Unlock le fichier en entier
 */
int unlock_whole_file(int fd) {
    struct flock fl = {.l_type = F_UNLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 0};
    return fcntl(fd, F_SETLK, &fl);
}

/**
 * Met le fichier à la taille donnée en terme de bloc
 */
int set_new_size_for_file(int fd, struct inode_block *inode, size_t block_needed) {
    size_t already_having_block = compute_nb_block_data_with_size(inode->data.size);
    if (block_needed > already_having_block) {
        return add_nb_block_data_to_file(fd, inode, block_needed - already_having_block);
    } else if (block_needed < already_having_block) {
        return remove_nb_block_data_of_file(fd, inode, already_having_block - block_needed);
    }
    return EXIT_SUCCESS;
}

/**
 * Prepare l'inode a être écrit dedans en changeant sa taille, en donnant les adresses de tout le blocs à adresses
 */
int prepare_inode_for_write(int fd, struct inode_block *inode, ssize_t file_size, int **addresses) {
    size_t blocks_needed = compute_nb_block_data_with_size(file_size); // On calcule le nombre de blocs nécessaire

    if (set_new_size_for_file(fd, inode, blocks_needed) != EXIT_SUCCESS) { // On set la nouvelle taille de fichier
        return EXIT_FAILURE;
    }
    *addresses = get_nb_last_data_blocks_addresses_of_file(
        fd, inode, blocks_needed); // On récupère les adresses de bloc de données
    if (*addresses == NULL) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * Ecrit les données du map du file dans les blocs de données aux adresses données
 */
int write_blocks_from_file_map(int fd, const char *map, ssize_t file_size, int *addresses, size_t blocks_needed) {
    size_t byte_to_write = file_size; // Nombre des octets à écrire

    for (unsigned i = 0; i < blocks_needed; i++) { // Pour tout les blocs à écrire
        pthread_t *threads = NULL;
        int nb_threads = 1;

        struct data_block *data_block =
            (struct data_block *)load_block(fd, addresses[i], false, nb_threads, &threads); // On load le bloc de donnée

        if (data_block == NULL) {
            return EXIT_FAILURE;
        }

        cleanup_threads(threads, nb_threads);

        size_t size_to_write = byte_to_write > EFFECTIVE_BLOCK_SIZE ? EFFECTIVE_BLOCK_SIZE
                                                                    : byte_to_write; // On calcule la taille à écrire

        if (byte_to_write < EFFECTIVE_BLOCK_SIZE) { // Si c'est le dernier bloc à écrire
            set_init_data_block(
                (struct allocatable_block *)data_block); // On le réinitialise pour écraser les anciennes données
        }

        write_data_into_data_block(data_block, map + (file_size - byte_to_write),
                                   size_to_write);                   // On écrit les données dans le bloc
        cleanup_block(fd, (struct block *)data_block, addresses[i]); // On cleanup le bloc

        byte_to_write -= size_to_write; // On diminue le nombre restant d'octets à écrire
    }

    return EXIT_SUCCESS;
}

int write_data_file_into_inode(int fd, const char *fic, struct inode_block *inode) {
    int fd_fic = open(fic, O_RDONLY); // On récupère le descripteur de fichier en lecture seule
    if (fd_fic < 0) {
        perror("Opening file");
        return EXIT_FAILURE;
    }

    if (lock_whole_file(fd, F_RDLCK) < 0) { // On lock le fichier en entier
        perror("Lock whole file");
        close(fd_fic);
        return EXIT_FAILURE;
    }

    ssize_t file_size = get_file_size(fd_fic); // On récupère la taille du fichier
    if (file_size == -1) {
        goto cleanup;
    }

    int *addresses = NULL;
    if (prepare_inode_for_write(fd, inode, file_size, &addresses) !=
        EXIT_SUCCESS) { // On prépare l'inode à l'écriture du fichier
        goto cleanup;
    }

    char *map = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd_fic, 0); // On map le fichier en entier
    if (map == MAP_FAILED) {
        perror("Error when mapping the file");
        free(addresses);
        goto cleanup;
    }

    size_t blocks_needed = compute_nb_block_data_with_size(file_size); // On calcule le nombre de blocs nécessaires
    if (write_blocks_from_file_map(fd, map, file_size, addresses, blocks_needed) !=
        EXIT_SUCCESS) { // On écrit ces blocs dans les blocs de données à partir de la projection du fichier
        munmap(map, file_size);
        free(addresses);
        goto cleanup;
    }

    // Clean up
    munmap(map, file_size);
    free(addresses);
    unlock_whole_file(fd);
    close(fd_fic);

    inode->data.size = file_size;
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);

    return EXIT_SUCCESS;

cleanup:
    unlock_whole_file(fd);
    close(fd_fic);
    return EXIT_FAILURE;
}

/**
 * Prépare le fichier pour l'écriture de l'inode dans celui-ci, en mettant le descripteur dans fd_fic
 * et la projection dans map
 */
int prepare_file_for_inode_write(const char *fic, size_t file_size, int *fd_fic, char **map) {
    *fd_fic =
        open(fic, O_RDWR | O_CREAT, 0644); // On l'ouvre pour le projeté et écrire dedans, et en le créant si il le faut
    if (*fd_fic < 0) {
        perror("Opening file");
        return EXIT_FAILURE;
    }

    if (ftruncate(*fd_fic, file_size) < 0) { // On truncate le fichier pour qu'il soit de la bonne taille
        perror("Truncate file");
        close(*fd_fic);
        return EXIT_FAILURE;
    }

    if (lock_whole_file(*fd_fic, F_WRLCK) < 0) { // On lock le fichier en entier
        close(*fd_fic);
        return EXIT_FAILURE;
    }

    *map = mmap(NULL, file_size, PROT_WRITE, MAP_SHARED, *fd_fic, 0); // On projette le fichier
    if (*map == MAP_FAILED) {
        perror("Error when mapping the file");
        unlock_whole_file(*fd_fic);
        close(*fd_fic);
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}

/**
 * Ecrit les données aux adresses données dans le fichier projeté
 */
int write_inode_blocks_to_file_map(int fd, struct inode_block *inode, char *map, int *addresses, size_t nb_blocks) {
    size_t byte_to_write = inode->data.size; // Le nombre d'octets à écrire

    for (unsigned i = 0; i < nb_blocks; i++) { // Pour tout les blocs à lire
        pthread_t *threads = NULL;
        int nb_threads = 1;

        struct data_block *data_block =
            (struct data_block *)load_block(fd, addresses[i], true, nb_threads, &threads); // On load en lecture le bloc
        if (data_block == NULL) {
            return EXIT_FAILURE;
        }

        size_t size_to_write = (byte_to_write > EFFECTIVE_BLOCK_SIZE) ? EFFECTIVE_BLOCK_SIZE
                                                                      : byte_to_write; // On calcule la taille à écrire

        memcpy(map + (inode->data.size - byte_to_write), data_block->data,
               size_to_write); // On copie les données dans la projection du fichier

        // On cleanup
        cleanup_threads(threads, nb_threads);
        cleanup_block(fd, (struct block *)data_block, addresses[i]);

        byte_to_write -= size_to_write; // On diminue le nombre restant d'octets à écrire
    }

    return EXIT_SUCCESS;
}

int write_data_inode_into_file(int fd, const char *fic, struct inode_block *inode) {
    int fd_fic;                                                           // Descripteur du fichier à écrire
    char *map;                                                            // Projection du fichier à écrire
    size_t nb_blocks = compute_nb_block_data_with_size(inode->data.size); // On calcule le nombre de blocs à écrire

    if (prepare_file_for_inode_write(fic, inode->data.size, &fd_fic, &map) !=
        EXIT_SUCCESS) { // On prépare le fichier à écrire
        return EXIT_FAILURE;
    }

    int *addresses =
        get_nb_last_data_blocks_addresses_of_file(fd, inode, nb_blocks); // Adresses des blocs de données à lires
    if (addresses == NULL) {
        munmap(map, inode->data.size);
        unlock_whole_file(fd_fic);
        close(fd_fic);
        return EXIT_FAILURE;
    }

    if (write_inode_blocks_to_file_map(fd, inode, map, addresses, nb_blocks) !=
        EXIT_SUCCESS) { // On écrit les blocs de données dans le fichier
        free(addresses);
        munmap(map, inode->data.size);
        unlock_whole_file(fd_fic);
        close(fd_fic);
        return EXIT_FAILURE;
    }

    // On cleanup tout
    free(addresses);
    munmap(map, inode->data.size);
    unlock_whole_file(fd_fic);
    close(fd_fic);

    return EXIT_SUCCESS;
}

/**
 * Ecrit les données des blocs de données aux adresses données en argument dans celles données aussi en arguments
 */
int write_inode_blocks_into_inode(int fd, int *to_read, int *to_write, size_t size, size_t nb_blocks) {

    size_t byte_to_write = size; // Nombre des octets à écrire

    for (unsigned i = 0; i < nb_blocks; i++) { // Pour tout les blocs à écrire
        pthread_t *threads_write = NULL;
        pthread_t *threads_read = NULL;
        int nb_threads = 1;

        struct data_block *data_block_to_write = (struct data_block *)load_block(
            fd, to_write[i], false, nb_threads, &threads_write); // On load le bloc de donnée

        if (data_block_to_write == NULL) {
            return EXIT_FAILURE;
        }

        struct data_block *data_block_to_read = (struct data_block *)load_block(
            fd, to_read[i], false, nb_threads, &threads_read); // On load le bloc de donnée

        cleanup_threads(threads_write, nb_threads);
        if (data_block_to_read == NULL) {
            cleanup_block(fd, (struct block *)data_block_to_write, to_write[i]);
            return EXIT_FAILURE;
        }

        size_t size_to_write = byte_to_write > EFFECTIVE_BLOCK_SIZE ? EFFECTIVE_BLOCK_SIZE
                                                                    : byte_to_write; // On calcule la taille à écrire

        if (byte_to_write < EFFECTIVE_BLOCK_SIZE) { // Si c'est le dernier bloc à écrire
            set_init_data_block((struct allocatable_block *)
                                    data_block_to_write); // On le réinitialise pour écraser les anciennes données
        }

        write_data_into_data_block(data_block_to_write, data_block_to_read->data,
                                   size_to_write);                           // On écrit les données dans le bloc
        cleanup_block(fd, (struct block *)data_block_to_write, to_write[i]); // On cleanup le bloc

        cleanup_threads(threads_read, nb_threads);
        cleanup_block(fd, (struct block *)data_block_to_read, to_read[i]);

        byte_to_write -= size_to_write; // On diminue le nombre restant d'octets à écrire
    }

    return EXIT_SUCCESS;
}

int write_data_inode_into_inode(int fd, struct inode_block *to_read, struct inode_block *to_write) {
    int *addrs_write = NULL;
    if (prepare_inode_for_write(fd, to_write, to_read->data.size, &addrs_write) !=
        EXIT_SUCCESS) { // On prépare l'inode à l'écriture du fichier
        return EXIT_FAILURE;
    }

    size_t nb_blocks = compute_nb_block_data_with_size(to_read->data.size); // On calcule le nombre de blocs à lire
    int *addrs_read = get_nb_last_data_blocks_addresses_of_file(fd, to_read, nb_blocks);
    if (addrs_read == NULL) {
        free(addrs_write);
        return EXIT_FAILURE;
    }

    if (write_inode_blocks_into_inode(fd, addrs_read, addrs_write, to_read->data.size, nb_blocks) !=
        EXIT_SUCCESS) { // On écrit les blocs de données à lire dans ceux à écrire
        free(addrs_read);
        free(addrs_write);
        return EXIT_FAILURE;
    }

    // Clean up
    free(addrs_read);
    free(addrs_write);

    to_write->data.size = to_read->data.size;
    get_hash_of(&to_write->data, EFFECTIVE_BLOCK_SIZE, to_write->info.hash);

    return EXIT_SUCCESS;
}

int print_inode_block(int fd, struct inode_block *inode) {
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
/**
 * Prepare le dernier bloc de donnée du fichier en l'ajoutant dans l'adresse donnée
 */
int prepare_last_block_for_add(int fd, struct inode_block *inode, struct data_block **data_block, int *addr,
                               size_t nb_threads_for_sha1, pthread_t **threads) {
    int *last_addr = get_nb_last_data_blocks_addresses_of_file(fd, inode, 1);
    if (last_addr == NULL) {
        return EXIT_FAILURE;
    }
    *addr = last_addr[0];
    free(last_addr);

    *data_block = (struct data_block *)load_block(fd, *addr, false, nb_threads_for_sha1, threads);
    if (*data_block == NULL) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * Reload le datablock avec la nouvelle taille donnée et en donnant la dernière adresse du bloc
 */
int reload_data_block_for_add(int fd, struct inode_block *inode, struct data_block **data_block, int *addr,
                              size_t written_size, size_t nb_threads_for_sha1, pthread_t **threads) {
    if (*data_block != NULL) {                                   // Si existait
        cleanup_block(fd, (struct block *)(*data_block), *addr); // On cleanup le bloc
    }
    if (set_new_size_for_file(fd, inode, compute_nb_block_data_with_size(written_size)) !=
        EXIT_SUCCESS) { // On set sa nouvelle taille
        return EXIT_FAILURE;
    }
    return prepare_last_block_for_add(fd, inode, data_block, addr, nb_threads_for_sha1, threads);
}

int write_input_into_inode(int fd, struct inode_block *inode, bool overwrite) {
    if (overwrite && set_new_size_for_file(fd, inode, 0) != EXIT_SUCCESS) {
        return EXIT_FAILURE;
    }

    char buffer[EFFECTIVE_BLOCK_SIZE];      // Buffer pour récupérer l'input
    size_t written_size = inode->data.size; // La taille déjà écrite

    struct data_block *data_block = NULL; // Le bloc de donnée courant
    int addr = -1;                        // L'adresse du bloc de donnée courant
    pthread_t *threads = NULL;
    size_t nb_threads_for_sha1 = 1;

    if (written_size % EFFECTIVE_BLOCK_SIZE !=
        0) { // Si on est pas en overwrite et que le dernier bloc n'est pas complet
        if (prepare_last_block_for_add(fd, inode, &data_block, &addr, nb_threads_for_sha1, &threads) != EXIT_SUCCESS) {
            return EXIT_FAILURE;
        }
    }

    while (1) { // On boucle tant que l'utilisateur ne veut pas arrêter
        size_t n = read(STDIN_FILENO, buffer, EFFECTIVE_BLOCK_SIZE); // On lis l'entrée standard
        if (n == 0) {                                                // Si il n'y a plus y a rien à lire : EOF
            break;
        }

        if (written_size % EFFECTIVE_BLOCK_SIZE == 0) { // Si on doit passer à un nouveau bloc
            if (reload_data_block_for_add(fd, inode, &data_block, &addr, written_size + n, nb_threads_for_sha1,
                                          &threads) != EXIT_SUCCESS) { // On le reload avec la nouvelle taille
                return EXIT_FAILURE;
            }
        }
        if (threads != NULL) {
            cleanup_threads(threads, nb_threads_for_sha1);
            threads = NULL;
        }
        size_t offset_in_block = written_size % EFFECTIVE_BLOCK_SIZE;     // Offset du bloc à écrire
        size_t to_write = MIN(n, EFFECTIVE_BLOCK_SIZE - offset_in_block); // Nombre donnée à écrire dans le premier bloc
        add_data_into_data_block(data_block, buffer, offset_in_block, to_write); // On ajoute les données dans le bloc

        // On update la nouvelle taille
        written_size += to_write;
        inode->data.size = written_size;
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);

        if (to_write < n) { // Si il reste des données à écrire
            if (reload_data_block_for_add(fd, inode, &data_block, &addr, written_size + n, nb_threads_for_sha1,
                                          &threads) != EXIT_SUCCESS) { // On load un nouveau bloc
                return EXIT_FAILURE;
            }
            if (threads != NULL) {
                cleanup_threads(threads, nb_threads_for_sha1);
                threads = NULL;
            }
            write_data_into_data_block(data_block, buffer + to_write, n - to_write); // On écrit les données

            // On update une nouvelle fois la taille
            written_size += n - to_write;
            inode->data.size = written_size;
            get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
        }
    }

    if (data_block != NULL) { // On cleanup à la fin
        cleanup_block(fd, (struct block *)data_block, addr);
    }
    return EXIT_SUCCESS;
}

/**
 * Prepare l'inode a être écrite par ajout en changeant sa taille, en donnant les adresses des dernier blocs ajouté
 */
int prepare_inode_for_add(int fd, struct inode_block *inode, ssize_t file_size, int **addresses,
                          size_t *nb_blocks_to_write) {
    size_t nb_blocks = compute_nb_block_data_with_size(inode->data.size);
    size_t blocks_needed =
        compute_nb_block_data_with_size(inode->data.size + file_size); // On calcule le nombre de blocs nécessaire

    size_t size_inode_before_add = inode->data.size;
    if (set_new_size_for_file(fd, inode, blocks_needed) != EXIT_SUCCESS) { // On set la nouvelle taille de fichier
        return EXIT_FAILURE;
    }
    *nb_blocks_to_write = blocks_needed - nb_blocks;         // Nombre de block à écrire
    if (size_inode_before_add % EFFECTIVE_BLOCK_SIZE != 0) { // Rajoute un pour la fin du dernier bloc
        *nb_blocks_to_write += 1;
    }
    *addresses = get_nb_last_data_blocks_addresses_of_file(
        fd, inode, *nb_blocks_to_write); // On récupère les adresses de bloc de données
    if (*addresses == NULL) {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

/**
 * Ajoute les données du map du file dans les blocs de données aux adresses données
 */
int add_blocks_from_file_map(int fd, const char *map, ssize_t file_size, size_t inode_size, int *addresses,
                             size_t blocks_to_write) {
    size_t byte_to_write = file_size; // Nombre des octets à écrire

    for (unsigned i = 0; i < blocks_to_write; i++) { // Pour tout les blocs à écrire
        pthread_t *threads = NULL;
        int nb_threads = 1;

        struct data_block *data_block =
            (struct data_block *)load_block(fd, addresses[i], false, nb_threads, &threads); // On load le bloc de donnée

        if (data_block == NULL) {
            return EXIT_FAILURE;
        }

        cleanup_threads(threads, nb_threads);

        // On calcule le début de où on commence à écrire
        size_t deb = i == 0 && inode_size % EFFECTIVE_BLOCK_SIZE != 0 ? ((inode_size % EFFECTIVE_BLOCK_SIZE)) : 0;

        // On calcule la taille à écrire
        size_t size_to_write =
            (byte_to_write + deb > EFFECTIVE_BLOCK_SIZE) ? size_to_write = EFFECTIVE_BLOCK_SIZE - deb : byte_to_write;

        add_data_into_data_block(data_block, map + (file_size - byte_to_write), deb,
                                 size_to_write);                     // On ajoute les données dans le bloc
        cleanup_block(fd, (struct block *)data_block, addresses[i]); // On cleanup le bloc

        byte_to_write -= size_to_write; // On diminue le nombre restant d'octets à écrire
    }

    return EXIT_SUCCESS;
}

int add_data_file_into_inode(int fd, const char *fic, struct inode_block *inode) {
    int fd_fic = open(fic, O_RDONLY); // On récupère le descripteur de fichier en lecture seule
    if (fd_fic < 0) {
        perror("Opening file");
        return EXIT_FAILURE;
    }

    if (lock_whole_file(fd, F_RDLCK) < 0) { // On lock le fichier en entier
        perror("Lock whole file");
        close(fd_fic);
        return EXIT_FAILURE;
    }

    ssize_t file_size = get_file_size(fd_fic); // On récupère la taille du fichier
    if (file_size == -1) {
        goto cleanup;
    }

    int *addresses = NULL;
    size_t nb_blocks_to_write;
    size_t size_inode_before_add = inode->data.size;
    if (prepare_inode_for_add(fd, inode, file_size, &addresses, &nb_blocks_to_write) !=
        EXIT_SUCCESS) { // On prépare l'inode à l'écriture du fichier
        goto cleanup;
    }

    char *map = mmap(NULL, file_size, PROT_READ, MAP_PRIVATE, fd_fic, 0); // On map le fichier en entier
    if (map == MAP_FAILED) {
        perror("Error when mapping the file");
        free(addresses);
        goto cleanup;
    }

    if (add_blocks_from_file_map(fd, map, file_size, size_inode_before_add, addresses, nb_blocks_to_write) !=
        EXIT_SUCCESS) { // On ajoute ces blocs dans les blocs de données à partir de la projection du fichier
        munmap(map, file_size);
        free(addresses);
        goto cleanup;
    }

    // Clean up
    munmap(map, file_size);
    free(addresses);
    unlock_whole_file(fd);
    close(fd_fic);

    inode->data.size = size_inode_before_add + file_size;
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);

    return EXIT_SUCCESS;

cleanup:
    unlock_whole_file(fd);
    close(fd_fic);
    return EXIT_FAILURE;
}

struct super_block *get_super_block_to_read(int fd) {
    pthread_t *threads = NULL;
    size_t nb_threads = 1;
    struct super_block *sp = load_super_block(fd, true, nb_threads, &threads);
    cleanup_threads(threads, nb_threads);
    return sp;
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

void remove_inodes(int fd, char **files, int size) {
    pthread_t *threads;
    struct super_block *sp = load_super_block(fd, false, 1, &threads);

    cleanup_threads(threads, 1);

    if (sp == NULL)
        return;

    for (int i = 0; i < size; i++) {
        struct inode_block_with_address *inodewa = get_inode_block(fd, files[i], sp, false, true, true);

        if (inodewa == NULL || !is_existing_file(inodewa->inode) || !is_same_name_file(inodewa->inode, files[i])) {
            fprintf(stderr, "File %s does not exist !\n", files[i]);
            if (inodewa != NULL)
                cleanup_inode_block_with_address(fd, inodewa);
            continue;
        }

        size_t size = compute_nb_block_data_with_size(inodewa->inode->data.size);

        remove_nb_block_data_of_file(fd, inodewa->inode, size);

        if (deallocate_inode_block(fd, inodewa, sp) == EXIT_FAILURE) {
            fprintf(stderr, "Failure when removing %s !\n", files[i]);
        }

        cleanup_inode_block_with_address(fd, inodewa);
    }

    cleanup_super_block(fd, sp);
    close(fd);
}

int change_rights(int fd, char **list, bool read, bool changed_read, bool write, bool changed_write, int size) {
    pthread_t *thread = NULL;
    struct super_block *sp = load_super_block(fd, false, 1, &thread);

    for (int j = 0; j < size; j++) {
        struct inode_block_with_address *inodewa = get_inode_block(fd, list[j], sp, false, true, false);
        if (inodewa == NULL) {
            cleanup_threads(thread, 1);
            cleanup_super_block(fd, sp);
            return EXIT_FAILURE;
        }

        int lock_read = get_lock_read(inodewa->inode);
        int lock_write = get_lock_write(inodewa->inode);

        if (!changed_read)
            read = get_rights_read(inodewa->inode);
        if (!changed_write)
            write = get_rights_write(inodewa->inode);

        uint32_t newFlags = get_flags(read, write, lock_read, lock_write, 1);
        set_flags_inode_block(inodewa->inode, newFlags);

        cleanup_inode_block_with_address(fd, inodewa);
    }

    cleanup_threads(thread, 1);
    cleanup_super_block(fd, sp);
    return EXIT_SUCCESS;
}

bool contains_inode_name(char **list, int size, struct inode_block *inode) {
    for (int i = 0; i < size; i++) {
        if (is_same_name_file(inode, list[i])) {
            return true;
        }
    }
    return false;
}

int list_inodes(int fd, struct inode_block_with_address ***out_list, int32_t *nb_bitmaps, char **list_args, int size) {
    if (out_list == NULL || nb_bitmaps == NULL)
        return -1;

    struct super_block *sp = get_super_block_to_read(fd);
    if (sp == NULL)
        return -1;

    *nb_bitmaps = get_nb_bitmaps(sp->data.nb_b);
    int nb_inodes = sp->data.nb_i;
    int correct_size = (size > 0) ? size : nb_inodes;

    bool *found_args = calloc(correct_size, sizeof(*found_args));
    struct inode_block_with_address **list = malloc(correct_size * sizeof(*list));

    if (list == NULL || found_args == NULL) {
        perror("Error while allocating the inode list or found_args!\n");
        free(list);
        free(found_args);
        return -1;
    }

    pthread_t *threads = NULL;
    size_t nb_threads_for_sha1 = 1;
    int count = 0;
    bool error = false;

    for (int32_t i = 0; i < nb_inodes; i++) {
        int addr = 1 + *nb_bitmaps + i;

        struct inode_block *inode = load_inode_block(fd, i, true, *nb_bitmaps, nb_threads_for_sha1, &threads);
        if (inode == NULL) {
            cleanup_threads(threads, nb_threads_for_sha1);
            error = true;
            break;
        }

        if (!is_existing_file(inode) || (size > 0 && list_args && !contains_inode_name(list_args, size, inode))) {
            cleanup_threads(threads, nb_threads_for_sha1);
            continue;
        }

        if (size > 0) {
            for (int a = 0; a < size; a++) {
                if (is_same_name_file(inode, list_args[a])) {
                    found_args[a] = true;
                    break;
                }
            }
        }

        struct inode_block_with_address *entry = malloc(sizeof(*entry));
        if (entry == NULL) {
            perror("Error malloc inode_block_with_address");
            cleanup_threads(threads, nb_threads_for_sha1);
            error = true;
            break;
        }

        entry->addr = addr;
        entry->inode = inode;
        entry->is_read = true;
        entry->is_block_locked = true;
        entry->is_file_locked = false;
        list[count++] = entry;

        lock_block_range(fd, true, entry->addr, 1);
        cleanup_threads(threads, nb_threads_for_sha1);
    }

    for (int i = 0; i < size; i++) {
        if (!found_args[i]) {
            fprintf(stderr, "File '%s' not found.\n", list_args[i]);
            error = true;
        }
    }

    if (count == 0 || error) {
        for (int j = 0; j < count; j++)
            free(list[j]);
        free(list);
        free(found_args);
        *out_list = NULL;
        return -1;
    }

    free(found_args);
    *out_list = list;
    return count;
}

/**
 * Charge et verrouille les nb premiers blocs du conteneur
 */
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

/**
 * Cleanup les nb premiers blocs du conteneur chargés
 */
void cleanup_nb_first_blocks(int fd, struct block *blocks, unsigned nb_blocks) {
    size_t block_size = get_block_size();
    munmap(blocks, nb_blocks * block_size);
    unlock_block_range(fd, 0, nb_blocks);
}

/**
 * Retourne true si la taille du conteneur est cohérente avec le nombre de bloc
 */
bool verify_size_of_container(int fd, unsigned nb_blocks) {
    struct stat st;
    if (fstat(fd, &st) == -1) {
        perror("fstat");
        close(fd);
        return 1;
    }
    // Verify if size of container is the number of blocks
    return st.st_size == nb_blocks * sizeof(struct block);
}

/**
 * Retourne true si le magic number du super bloc est valide
 */
bool verify_magic_number(struct super_block *sp) {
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
bool verify_coherence_superblock_data(struct super_block *sp) {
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
bool verify_types_of_blocks(struct super_block *sp, struct block *blocks) {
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
bool verify_allocated(struct super_block *sp, struct block *blocks) {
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
