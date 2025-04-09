#include "inode_block.h"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

struct inode_block *initialisation_inode_bloc(uint32_t flags) {
    /* Mise en place de la première partie de la structure : bloc_info */
    size_t taille_bloc = get_block_size();
    struct inode_block *ib_bloc = aligned_alloc(taille_bloc, taille_bloc);
    memset(ib_bloc, 0, taille_bloc);
    ib_bloc->info.type = INode;

    /* Mise en place de la deuxième partie de la structure : inode_bloc_data */
    /* Avec tous les champs à 0 */
    ib_bloc->data.flags = flags;
    /*

    Si l'on prends la deuxième déclaraction, on aurait une instanciation de flags tel que :

    // Utilisation d'une fonction de traduction de droit ou verrouillage
    int d = traduction_droit_ou_verrouillage(droit);
    int v = traduction_droit_ou_verrouillage(verrouillage);

    On peut maintenant placer tout ça dans flags :
    ib_bloc -> data.flags = (1 & 0x1) << 5 | (d & 0x3) << 3 | (v & 0x3) << 1 | (rep_ou_fichier & 0x1)

    */
    ib_bloc->data.size = 0;
    ib_bloc->data.creation_date = 0;
    ib_bloc->data.last_access_date = 0;
    ib_bloc->data.last_modification_date = 0;

    memset(ib_bloc->data.name, 0, sizeof(ib_bloc->data.name));
    memset(ib_bloc->data.addresses, -1, sizeof(ib_bloc->data.addresses));
    ib_bloc->data.double_interaction_block_nb = -1;
    memset(ib_bloc->data.extension, 0, sizeof(ib_bloc->data.extension));

    get_hash_of(&ib_bloc->data, EFFECTIVE_BLOCK_SIZE, ib_bloc->info.hash);

    return ib_bloc;
}

/*

int traduction_droit_ou_verrouillage(char *c){
    if(strcmp(c, "rw") == 0) return 3;
    else if(strcmp(c, "r") == 0) return 1;
    else if(strcmp(c, "w") == 0) return 2;

    return 0;
}

*/

int nom_inode_bloc(struct inode_block *inode, const char *nom) {
    /* Faire en sorte de sortir les '/' présent au début de la chaine */
    while (*nom == '/')
        nom++;

    if (*nom == '\0') {
        perror("Nom d'inode vide !\n");
        return EXIT_FAILURE;
    }

    size_t taille = strlen(nom);
    if (taille > 255) {
        perror("Nom d'inode trop long !\n");
        return EXIT_FAILURE;
    }

    for (size_t i = 0; i < taille; i++) {
        if (nom[i] == '/' || nom[i] == '\0') {
            fprintf(stderr, "Nom invalide !\n");
            return EXIT_FAILURE;
        }
    }

    memcpy(inode->data.name, nom, taille);
    memset(inode->data.name + taille, 0, INODE_NAME_LEN - taille);

    return EXIT_SUCCESS;
}
