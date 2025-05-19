#include "chmod.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"
#include "../structures/inode_block.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int chmod_cmd(const struct command *c) {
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

    int res = change_rights(fd, list, read, changed_read, write, changed_write, size);

    for (int x = 0; x < size; x++)
        free(list[x]);

    free(list);
    close(fd);
    return res;
}
