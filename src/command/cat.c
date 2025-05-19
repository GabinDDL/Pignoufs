#include "cat.h"

#include "../container/container_inode_management.h"
#include "../container/container_read.h"
#include "../container/container_utils.h"
#include "../structures/inode_block.h"

#include <stdio.h>
#include <unistd.h>

int cat_cmd(const struct command *c) {
    /* On vérifie la nature de la commande */
    if (c->command_type != Cat) {
        perror("Cp run the wrong command");
        return EXIT_FAILURE;
    }

    /* On vérifie le nombre d'arguments donnés */
    if (c->nb_args != 1) {
        fprintf(stderr, "Wrong number of argument for cat : %ld should be 1.\n", c->nb_args);
        return EXIT_FAILURE;
    }

    if (!is_system_name_file(c->args[0])) { // Si le fichier n'est pas du système
        fprintf(stderr, "We can only read data of a system file.\n");
        return EXIT_FAILURE;
    }

    /* Ouverture du container */
    int fd = open_container_to_read_write(c->container_path);
    if (fd < 0) {
        close(fd);
        return EXIT_FAILURE;
    }

    /* Récupération de l'inode */
    struct inode_block_with_address *inodewa = get_inode_of_container(fd, c->args[0], false, true, true, true);
    if (inodewa == NULL) {
        close(fd);
        return EXIT_FAILURE;
    }

    /* Affichage de tout les blocs de données contenus dans l'inode */
    int res = print_inode_block(fd, inodewa->inode);

    cleanup_inode_block_with_address(fd, inodewa);

    close(fd);
    return res;
}
