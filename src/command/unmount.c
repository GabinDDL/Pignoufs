#include "unmount.h"
#include <stdio.h>

int unmount_cmd(struct command *command) {
    if (command->command_type != Unmount) {
        perror("Unmount run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 0) {
        fprintf(stderr, "Wrong number of argument for unmount : %ld should be 0.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    return manage_container_mount(command->container_path, false);
}
