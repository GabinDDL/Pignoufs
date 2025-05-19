#include "rm.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"

#include <stdio.h>
#include <unistd.h>

int rm_cmd(const struct command *c) {
    if (c->command_type != Rm) {
        perror("Rm run the wrong command");
        return EXIT_FAILURE;
    }

    if (c->nb_args < 1) {
        fprintf(stderr, "Wrong number of argument for rm : %ld should be at least 1.\n", c->nb_args);
        return EXIT_FAILURE;
    }

    char **files = malloc(c->nb_args * sizeof(char *));
    int size = 0;
    for (int i = 0; i < c->nb_args; i++) {
        if (!is_system_name_file(c->args[i])) {
            fprintf(stderr, "%s isn't a system file !\n", c->args[i]);
            continue;

        } else {
            files[size++] = c->args[i];
        }
    }

    if (size == 0) {
        fprintf(stderr, "No existing files to remove.\n");
        free(files);
        return EXIT_FAILURE;
    }

    int fd = open_container_to_read_write(c->container_path);
    if (fd != 0)
        remove_inodes(fd, files, size);

    free(files);
    close(fd);

    return EXIT_SUCCESS;
}
