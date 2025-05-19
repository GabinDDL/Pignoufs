#include "add.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"
#include "../container/container_write.h"

#include <stdio.h>
#include <unistd.h>

int add_cmd(const struct command *command) {
    if (command->command_type != Add) {
        perror("Add run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 2) {
        fprintf(stderr, "Wrong number of argument for add : %ld should be 2.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    // Si ce sont des fichiers du système
    bool is_system_file1 = is_system_name_file(command->args[0]);
    bool is_system_file2 = is_system_name_file(command->args[1]);
    if (is_system_file1 || !is_system_file2) { // Si le premier fichier est du système ou le deuxième pas du système
        fprintf(stderr, "We can only add data of a non system file into a system file.\n");
        return EXIT_FAILURE;
    }
    int fd = open_container_to_read_write(command->container_path); // On ouvre le conteneur
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int res = EXIT_FAILURE;
    // On prend l'inode qui peut être créée, en écriture et avec les blocs verrouillés
    struct inode_block_with_address *inodewa = get_inode_of_container(fd, command->args[1], true, false, true, true);
    if (inodewa == NULL) {
        goto cleanup;
    }
    // On ajoute les données de l'inode dans le fichier
    res = add_data_file_into_inode(fd, command->args[0], inodewa->inode);
    cleanup_inode_block_with_address(fd, inodewa);

cleanup:
    close(fd);
    return res;
}
