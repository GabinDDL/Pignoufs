#include "mount.h"

int mount_cmd(struct command *command) {
    if (command->command_type != Mount) {
        perror("Mount run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 0) {
        fprintf(stderr, "Wrong number of argument for mount : %ld should be 0.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    return manage_container_mount(command->container_path, true);
}
