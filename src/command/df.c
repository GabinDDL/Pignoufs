#include "df.h"

#include "../container/container_load.h"
#include "../container/container_read.h"
#include "../container/container_utils.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int df_cmd(const struct command *command) {
    if (command->command_type != Df) {
        perror("Df run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 0 && command->nb_args != 1) {
        fprintf(stderr, "Wrong number of argument for df : %ld should be 0 or 1.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    int fd = open_container_to_read(command->container_path);

    if (command->nb_args == 1 && strcmp(command->args[0], "-nbd") == 0) {
        size_t nbd = get_nb_free_byte_of_container(fd);
        if (nbd < 0) {
            return EXIT_FAILURE;
        }
        printf("%ld\n", nbd);
        close(fd);
        return EXIT_SUCCESS;
    }
    struct super_block *sp = get_super_block_to_read(fd);
    if (sp == NULL) {
        close(fd);
        return EXIT_FAILURE;
    }
    if (command->nb_args == 0) {
        printf("%d\n", sp->data.nb_l);
        goto cleanup;
    }
    if (strcmp(command->args[0], "-s") == 0) {
        printf("%d\n", sp->data.nb_b * EFFECTIVE_BLOCK_SIZE);
    } else if (strcmp(command->args[0], "-nbb") == 0) {
        printf("%d\n", sp->data.nb_b);
    } else if (strcmp(command->args[0], "-nbi") == 0) {
        printf("%d\n", sp->data.nb_i);
    } else if (strcmp(command->args[0], "-nba") == 0) {
        printf("%d\n", sp->data.nb_a);
    } else if (strcmp(command->args[0], "-nbf") == 0) {
        printf("%d\n", sp->data.nb_f);
    } else {
        fprintf(stderr, "Wrong flag given for df\n");
        cleanup_super_block(fd, sp);
        close(fd);
        return EXIT_FAILURE;
    }

cleanup:
    cleanup_super_block(fd, sp);
    close(fd);

    return EXIT_SUCCESS;
}
