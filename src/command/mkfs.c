#include "mkfs.h"

#include "../container/container_initialization.h"
#include "../utils/int_utils.h"

#include <stdio.h>

int mkfs_cmd(const struct command *command) {
    if (command->command_type != Mkfs) {
        perror("Mkfs run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 2) {
        fprintf(stderr, "Wrong number of argument for mkfs : %ld should be 2.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    if (!is_numeric(command->args[0]) || !is_numeric(command->args[1])) {
        fprintf(stderr, "Args for mkfs should be numerical.\n");
        return EXIT_FAILURE;
    }
    int32_t nb_inodes = atoi(command->args[0]);
    int32_t nb_allocatable = atoi(command->args[1]);

    if (nb_inodes < 0 || nb_allocatable < 0) {
        fprintf(stderr, "Args for mkfs should be non-negative.\n");
        return EXIT_FAILURE;
    }

    return init_container(command->container_path, nb_inodes, nb_allocatable);
}
