#include "chmod.h"

int chmod_cmd(struct command *c) {
    /* On vérifie la nature de la commande */
    if (c->command_type != Chmod) {
        perror("Chmod run the wrong command");
        return EXIT_FAILURE;
    }

    /* On vérifie le nombre d'arguments donnés */
    if (c->nb_args < 2) {
        fprintf(stderr, "Wrong number of argument for chmod : %ld should be at least 2.\n", c->nb_args);
        return EXIT_FAILURE;
    }

    bool read = false;
    bool changed_read = false;
    bool write = false;
    bool changed_write = false;

    char **list = malloc((c->nb_args) * sizeof(char *));
    int size = 0;
    for (int i = 0; i < c->nb_args; i++) {
        if (strcmp(c->args[i], "+r") == 0) {
            read = true;
            changed_read = true;
        } else if (strcmp(c->args[i], "-r") == 0) {
            changed_read = true;
        } else if (strcmp(c->args[i], "+w") == 0) {
            write = true;
            changed_write = true;
        } else if (strcmp(c->args[i], "-w") == 0) {
            changed_write = true;
        } else if (!is_system_name_file(c->args[i])) { // Si le fichier n'est pas du système
            for (int x = 0; x < size; x++)
                free(list[x]);

            free(list);
            fprintf(stderr, "We can only change data of a system file.\n");
            return EXIT_FAILURE;
        } else {
            list[size] = strdup(c->args[i]);
            size++;
        }
    }

    if (size == 0) {
        fprintf(stderr, "No file specified to change rights.\n");
        free(list);
        return EXIT_FAILURE;
    }

    /* Ouverture du container */
    int fd = open_container_to_read_write(c->container_path);
    if (fd < 0) {
        close(fd);
        for (int x = 0; x < size; x++)
            free(list[x]);

        free(list);
        return EXIT_FAILURE;
    }

    for (int j = 0; j < size; j++) {
        struct inode_block_with_address *inodewa = get_inode_of_container(fd, list[j], false, false, false, false);
        if (inodewa == NULL) {
            close(fd);
            for (int x = 0; x < size; x++)
                free(list[x]);

            free(list);
            return EXIT_FAILURE;
        }

        int lock_read = get_lock_read(inodewa->inode);
        int lock_write = get_lock_write(inodewa->inode);

        if (!changed_read)
            read = get_lock_read(inodewa->inode);
        if (!changed_write)
            write = get_lock_write(inodewa->inode);

        uint32_t newFlags = get_flags(read, write, lock_read, lock_write, 1);
        set_flags_inode_block(inodewa->inode, newFlags);
        cleanup_inode_block_with_address(fd, inodewa);
    }

    for (int x = 0; x < size; x++)
        free(list[x]);

    free(list);
    close(fd);
    return EXIT_SUCCESS;
}
