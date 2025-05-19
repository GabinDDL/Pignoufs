#include "cp.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"
#include "../container/container_write.h"

#include <stdio.h>
#include <unistd.h>

int cp_cmd(const struct command *command) {
    if (command->command_type != Cp) {
        perror("Cp run the wrong command");
        return EXIT_FAILURE;
    }
    if (command->nb_args != 2) {
        fprintf(stderr, "Wrong number of argument for cp : %ld should be 2.\n", command->nb_args);
        return EXIT_FAILURE;
    }
    // Si ce sont des fichiers du système
    bool is_system_file1 = is_system_name_file(command->args[0]);
    bool is_system_file2 = is_system_name_file(command->args[1]);
    if (!is_system_file1 && !is_system_file2) { // Si les deux ne sont pas du système
        fprintf(stderr, "We cannot copy data of a non system file into another non system file.\n");
        return EXIT_FAILURE;
    }
    int fd = open_container_to_read_write(command->container_path); // On ouvre le conteneur
    if (fd < 0) {
        return EXIT_FAILURE;
    }
    int res = EXIT_FAILURE;
    if (is_system_file1 && !is_system_file2) { // Si le premier est un fichier du système et pas le deuxième
        // On prend l'inode qui doit exister, en lecture et avec les blocs verrouillés
        struct inode_block_with_address *inodewa =
            get_inode_of_container(fd, command->args[0], false, true, true, true);
        if (inodewa == NULL) {
            goto cleanup;
        }
        // On écrit les données de l'inode dans le fichier
        res = write_data_inode_into_file(fd, command->args[1], inodewa->inode);
        cleanup_inode_block_with_address(fd, inodewa);
        goto cleanup;
    }
    if (!is_system_file1 &&
        is_system_file2) { // Si le premier fichier n'est pas un fichier du système et le deuxième oui
        // On prend l'inode qui peut être créer, en écriture et avec les blocs verrouillés
        struct inode_block_with_address *inodewa =
            get_inode_of_container(fd, command->args[1], true, false, true, true);
        if (inodewa == NULL) {
            goto cleanup;
        }
        // On écrit les données du fichier dans l'inode
        res = write_data_file_into_inode(fd, command->args[0], inodewa->inode);
        cleanup_inode_block_with_address(fd, inodewa);
        goto cleanup;
    }
    // Si les deux fichiers sont du système
    struct inode_block_with_address *inodewa1 = get_inode_of_container(fd, command->args[0], false, true, true, true);
    if (inodewa1 == NULL) {
        goto cleanup;
    }
    struct inode_block_with_address *inodewa2 = get_inode_of_container(fd, command->args[1], true, false, true, true);
    if (inodewa2 == NULL) {
        cleanup_inode_block_with_address(fd, inodewa1);
        goto cleanup;
    }
    // On écrit les données de la première inode dans la deuxième
    res = write_data_inode_into_inode(fd, inodewa1->inode, inodewa2->inode);
    cleanup_inode_block_with_address(fd, inodewa1);
    cleanup_inode_block_with_address(fd, inodewa2);

cleanup:
    close(fd);
    return res;
}
