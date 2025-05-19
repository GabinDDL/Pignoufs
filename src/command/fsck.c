#include "fsck.h"

#include "../container/container_utils.h"
#include "../container/container_verification.h"

#include <stdio.h>
#include <unistd.h>

int fsck_cmd(const struct command *command) {
    if (command->command_type != Fsck) {
        perror("Fsck run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 0) {
        fprintf(stderr, "Wrong number of argument for fsck : %ld should be 0.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    // On ouvre le conteneur en lecture et écriture (obliger pour le unmount)
    int fd = open_container_to_read_write(command->container_path);

    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int res = EXIT_SUCCESS;

    if (verify_container(fd) != EXIT_SUCCESS) { // On vérifie le conteneur
        res = EXIT_FAILURE;
        fprintf(stderr, "Verification failed.\n");
    } else {
        printf("Verification succeed.\n");
    }
    close(fd);

    return res;
}
