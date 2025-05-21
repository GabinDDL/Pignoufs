#include "container_inode_management.h"

#include "../utils/string_utils.h"
#include "container_allocation.h"
#include "container_block_management.h"
#include "container_utils.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/**
 * Crée un nouvel inode du conteneur avec un nom, le verrouille en fonction de to_read et cleanup le superblock
 * quand il a finis avec
 */
static struct inode_block_with_address *create_inode_of_container(int fd, const char *name, bool to_read,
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

/**
 * Returns true if the list contains the name of inode
 */
static bool contains_inode_name(char **list, int size, struct inode_block *inode) {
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

int print_inodes_by_name(int fd, char *arg) {
    struct super_block *sp = get_super_block_to_read(fd);
    if (sp == NULL)
        return EXIT_FAILURE;

    int32_t nb_bitmaps = get_nb_bitmaps(sp->data.nb_b);
    int nb_inodes = sp->data.nb_i;
    int file_found = 0;

    for (int i = 0; i < nb_inodes; i++) {
        pthread_t *thread = NULL;
        struct inode_block *inode = load_inode_block(fd, i, true, nb_bitmaps, 1, &thread);
        if (inode == NULL) {
            cleanup_threads(thread, 1);
            cleanup_super_block(fd, sp);
            return EXIT_FAILURE;
        }

        if (!is_existing_file(inode)) {
            cleanup_threads(thread, 1);
            cleanup_inode_block(fd, inode, i, nb_bitmaps);
            continue;
        }

        file_found++;

        if (strstr(inode->data.name, arg) != NULL) {
            printf("%s\n", inode->data.name);
        }

        if (sp->data.nb_f == file_found) {
            cleanup_threads(thread, 1);
            cleanup_inode_block(fd, inode, i, nb_bitmaps);
            break;
        }

        cleanup_threads(thread, 1);
        cleanup_inode_block(fd, inode, i, nb_bitmaps);
    }

    cleanup_super_block(fd, sp);
    return EXIT_SUCCESS;
}

int print_inodes_by_date(int fd, bool creation_time, bool access_time, bool modification_time, char *arg) {
    struct super_block *sp = get_super_block_to_read(fd);
    if (sp == NULL)
        return EXIT_FAILURE;

    int32_t nb_bitmaps = get_nb_bitmaps(sp->data.nb_b);
    int nb_inodes = sp->data.nb_i;
    int file_found = 0;

    for (int i = 0; i < nb_inodes; i++) {
        pthread_t *thread = NULL;
        struct inode_block *inode = load_inode_block(fd, i, true, nb_bitmaps, 1, &thread);
        if (inode == NULL) {
            cleanup_threads(thread, 1);
            cleanup_super_block(fd, sp);
            return EXIT_FAILURE;
        }

        if (!is_existing_file(inode)) {
            cleanup_threads(thread, 1);
            cleanup_inode_block(fd, inode, i, nb_bitmaps);
            continue;
        }

        file_found++;

        time_t t;
        if (creation_time)
            t = ((time_t)inode->data.creation_date);
        else if (access_time)
            t = ((time_t)inode->data.last_access_date);
        else if (modification_time)
            t = ((time_t)inode->data.last_modification_date);

        struct tm tm_info;
        localtime_r(&t, &tm_info);
        char buffer[64];
        strftime(buffer, sizeof(buffer), "%b/%d/%H:%M", &tm_info);

        if (creation_time && strcmp(arg, buffer) == 0) {
            printf("%s\n", inode->data.name);
        } else if (access_time && strcmp(arg, buffer) == 0) {
            printf("%s\n", inode->data.name);
        } else if (modification_time && strcmp(arg, buffer) == 0) {
            printf("%s\n", inode->data.name);
        }

        if (sp->data.nb_f == file_found) {
            cleanup_threads(thread, 1);
            cleanup_inode_block(fd, inode, i, nb_bitmaps);
            break;
        }

        cleanup_threads(thread, 1);
        cleanup_inode_block(fd, inode, i, nb_bitmaps);
    }

    cleanup_super_block(fd, sp);
    return EXIT_SUCCESS;
}

int print_inodes_by_size(int fd, bool supSize, bool infSize, char *arg) {
    struct super_block *sp = get_super_block_to_read(fd);
    if (sp == NULL)
        return EXIT_FAILURE;

    int32_t nb_bitmaps = get_nb_bitmaps(sp->data.nb_b);
    int nb_inodes = sp->data.nb_i;
    int file_found = 0;

    for (int i = 0; i < nb_inodes; i++) {
        pthread_t *thread = NULL;
        struct inode_block *inode = load_inode_block(fd, i, true, nb_bitmaps, 1, &thread);
        if (inode == NULL) {
            cleanup_threads(thread, 1);
            cleanup_super_block(fd, sp);
            return EXIT_FAILURE;
        }

        if (!is_existing_file(inode)) {
            cleanup_threads(thread, 1);
            cleanup_inode_block(fd, inode, i, nb_bitmaps);
            continue;
        }

        file_found++;

        if (supSize && inode->data.size > atoi(arg + 1)) {
            printf("%s\n", inode->data.name);
        } else if (infSize && inode->data.size < atoi(arg + 1)) {
            printf("%s\n", inode->data.name);
        } else if (inode->data.size == atoi(arg)) {
            printf("%s\n", inode->data.name);
        }

        if (sp->data.nb_f == file_found) {
            cleanup_threads(thread, 1);
            cleanup_inode_block(fd, inode, i, nb_bitmaps);
            break;
        }

        cleanup_threads(thread, 1);
        cleanup_inode_block(fd, inode, i, nb_bitmaps);
    }

    cleanup_super_block(fd, sp);
    return EXIT_SUCCESS;
}