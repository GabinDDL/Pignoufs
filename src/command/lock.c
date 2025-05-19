#include "lock.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void loop_lock() {
    while (getchar() != '\n') {
    }
}

int lock_cmd(const struct command *command) {
    if (command->command_type != Lock) {
        perror("Lock run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 2) {
        fprintf(stderr, "Wrong number of argument for lock : %ld should be 2.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    if (!is_system_name_file(command->args[0])) {
        fprintf(stderr, "We can only lock file of system file.\n");
        return EXIT_FAILURE;
    }
    int fd = open_container_to_read_write(command->container_path);

    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int res = EXIT_FAILURE;

    bool to_read;
    if (strcmp(command->args[1], "w") == 0) {
        to_read = false;
        res = EXIT_SUCCESS;
    } else if (strcmp(command->args[1], "r") == 0) {
        to_read = true;
        res = EXIT_SUCCESS;
    } else {
        fprintf(stderr, "Unknown given arg %s.\n", command->args[1]);
        goto cleanup;
    }
    // On prend l'inode qui ne peut pas être crée, avec les droit selon le lock
    struct inode_block_with_address *inodewa =
        get_inode_of_container(fd, command->args[0], false, to_read, false, true);
    if (inodewa == NULL) {
        goto cleanup;
    }
    if (to_read) {
        printf("Read lock is taken.\n");
        loop_lock();
        cleanup_inode_block_with_address(fd, inodewa);
        printf("Read lock is released.\n");
    } else {
        printf("Write lock is taken.\n");
        loop_lock();
        cleanup_inode_block_with_address(fd, inodewa);
        printf("Write lock is released.\n");
    }

cleanup:
    close(fd);

    return res;
}
