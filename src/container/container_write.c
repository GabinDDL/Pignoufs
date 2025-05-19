#include "container_write.h"

#include "../utils/hash.h"
#include "../utils/int_utils.h"
#include "container_block_management.h"
#include "container_load.h"
#include "container_utils.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

/**
 * Donne la taille de fichier du descripteur
 */
static size_t get_file_size(int fd) {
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
static int lock_whole_file(int fd, short lock_type) {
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
static int unlock_whole_file(int fd) {
    struct flock fl = {.l_type = F_UNLCK, .l_whence = SEEK_SET, .l_start = 0, .l_len = 0};
    return fcntl(fd, F_SETLK, &fl);
}

/**
 * Met le fichier à la taille donnée en terme de bloc
 */
static int set_new_size_for_file(int fd, struct inode_block *inode, size_t block_needed) {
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
static int prepare_inode_for_write(int fd, struct inode_block *inode, ssize_t file_size, int **addresses) {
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
static int write_blocks_from_file_map(int fd, const char *map, ssize_t file_size, int *addresses,
                                      size_t blocks_needed) {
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
static int prepare_file_for_inode_write(const char *fic, size_t file_size, int *fd_fic, char **map) {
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
static int write_inode_blocks_to_file_map(int fd, struct inode_block *inode, char *map, int *addresses,
                                          size_t nb_blocks) {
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
static int write_inode_blocks_into_inode(int fd, int *to_read, int *to_write, size_t size, size_t nb_blocks) {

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
/**
 * Prepare le dernier bloc de donnée du fichier en l'ajoutant dans l'adresse donnée
 */
static int prepare_last_block_for_add(int fd, struct inode_block *inode, struct data_block **data_block, int *addr,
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
static int reload_data_block_for_add(int fd, struct inode_block *inode, struct data_block **data_block, int *addr,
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
static int prepare_inode_for_add(int fd, struct inode_block *inode, ssize_t file_size, int **addresses,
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
static int add_blocks_from_file_map(int fd, const char *map, ssize_t file_size, size_t inode_size, int *addresses,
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
