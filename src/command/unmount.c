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
    int fd = open_container_to_read_write(command->container_path); // On ouvre le conteneur
    if (fd == -1) {
        return EXIT_FAILURE;
    }

    return manage_container_mount(fd, false);
}
