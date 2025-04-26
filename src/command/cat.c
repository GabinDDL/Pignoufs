#include "cat.h"

int cat(struct command *c) {
    /* On vérifie la nature de la commande */
    if (c->command_type != Cat) {
        perror("Mauvaise commande !\n");
        return EXIT_FAILURE;
    }

    /* On vérifie le nombre d'arguments donnés */
    if (c->nb_args != 2) {
        perror("Nombres d'argument incorrects pour la commande cat !\n");
        return EXIT_FAILURE;
    }

    /* On cherche si le fichier existe bien dans le container */
    if (is_system_name_file(c->args[0])) {
        perror("Fichier inexistant dans le container !\n");
        return EXIT_FAILURE;
    }

    /* Ouverture du container */
    int fd = open_container_to_read(c->container_path);
    if (fd < 0) {
        close(fd);
        perror("Erreur lors de l'ouverture du container !\n");
        return EXIT_FAILURE;
    }

    /* Récupération de l'inode */
    struct inode_block_with_address *inodewa = get_inode_of_container(fd, c->args[0], false, true);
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