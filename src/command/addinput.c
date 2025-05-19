#include "addinput.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"
#include "../container/container_write.h"

#include <stdio.h>
#include <unistd.h>

int addinput_cmd(const struct command *command) {
    if (command->command_type != AddInput) {
        perror("AddInput run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 1) {
        fprintf(stderr, "Wrong number of argument for addinput : %ld should be 1.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    if (!is_system_name_file(command->args[0])) { // Si le fichier n'est pas du système
        fprintf(stderr, "We can only write data of input into a system file.\n");
        return EXIT_FAILURE;
    }
    int fd = open_container_to_read_write(command->container_path); // On ouvre le conteneur
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int res = EXIT_FAILURE;
    // On prend l'inode qui peut être créée, en écriture et avec les blocs verrouillés
    struct inode_block_with_address *inodewa = get_inode_of_container(fd, command->args[0], true, false, true, true);
    if (inodewa == NULL) {
        goto cleanup;
    }
    // On ajoute les données de l'input dans le fichier
    res = write_input_into_inode(fd, inodewa->inode, false);
    cleanup_inode_block_with_address(fd, inodewa);

cleanup:
    close(fd);
    return res;
}
