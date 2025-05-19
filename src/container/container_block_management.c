#include "container_block_management.h"

#include "../utils/hash.h"
#include "../utils/int_utils.h"
#include "container_allocation.h"
#include "container_load.h"
#include "container_utils.h"

#include <stdio.h>

size_t compute_nb_block_data_with_size(size_t size) {
    if (size % EFFECTIVE_BLOCK_SIZE == 0) {
        return size / EFFECTIVE_BLOCK_SIZE;
    }
    return ((size / EFFECTIVE_BLOCK_SIZE) + 1);
}

/**
 * Calcule le nombre de bloc d'indirection simple à ajouter en fonction du nombre courant de blocs de données et du
 * nombre de blocs de données à ajouter
 */
static size_t compute_nb_simple_indirection_to_add(size_t current_datas, size_t nb_to_add) {
    size_t before = current_datas <= INODE_NB_ADDRESS
                        ? 0
                        : ((current_datas - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs avant
    size_t after =
        (current_datas + nb_to_add <= INODE_NB_ADDRESS)
            ? 0
            : ((current_datas + nb_to_add - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs après
    return after - before;
}

/**
 * Calcule le nombre totale de blocs à ajouter en remplissant le booleen si un bloc de double indirection doit être
 * ajouté, et le nombre de bloc d'indirection simple à ajouter
 */
static size_t compute_nb_blocks_to_allocate(size_t nb_block_data, size_t nb_to_add, bool *has_double_to_add,
                                            size_t *nb_simple) {
    *has_double_to_add = nb_block_data <= INODE_NB_ADDRESS && nb_block_data + nb_to_add > INODE_NB_ADDRESS;
    *nb_simple = compute_nb_simple_indirection_to_add(nb_block_data, nb_to_add);
    return (*has_double_to_add ? 1 : 0) + *nb_simple + nb_to_add;
}

/**
 * Renvoie la liste des types de blocs à ajouter
 */
static BLOCK_TYPE *get_block_types(size_t nb_datas, bool has_double_to_add, size_t nb_simple) {
    BLOCK_TYPE *types = malloc(sizeof(BLOCK_TYPE) * ((has_double_to_add ? 1 : 0) + nb_simple + nb_datas));
    if (types == NULL) {
        perror("Error when malloc block types");
        return NULL;
    }

    unsigned idx_type = 0;
    if (has_double_to_add) {
        types[idx_type] = DoubleIndirection;
        idx_type++;
    }
    for (unsigned i = 0; i < nb_simple; i++) {
        types[idx_type] = SimpleIndirection;
        idx_type++;
    }
    for (unsigned i = 0; i < nb_datas; i++) {
        types[idx_type] = Data;
        idx_type++;
    }
    return types;
}

/**
 * Ecrit les adresses de blocs d'indirection simple dans le double
 */
static int write_simple_indirection_blocks_into_double(int fd, struct inode_block *inode, int *addr_blocks,
                                                       size_t nb_threads_for_sha1, size_t offset, size_t nb_simple,
                                                       size_t nb_block_data) {
    pthread_t *threads = NULL;
    // On load le bloc de double indirection du fichier
    struct address_block *double_block = (struct address_block *)load_block(fd, inode->data.double_interaction_block_nb,
                                                                            false, nb_threads_for_sha1, &threads);
    if (double_block == NULL) {
        return EXIT_FAILURE;
    }

    // On calcule l'index de où commencer dans le bloc d'indirection double
    size_t base_index =
        (nb_block_data <= INODE_NB_ADDRESS) ? 0 : ((nb_block_data - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1;

    cleanup_threads(threads, nb_threads_for_sha1);
    for (unsigned i = 0; i < nb_simple; i++) {
        double_block->address[base_index + i] = addr_blocks[offset + i]; // On remplit les adresses
    }

    get_hash_of(double_block->address, EFFECTIVE_BLOCK_SIZE, double_block->info.hash);        // On change le hash
    cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb); // On cleanup le bloc
    return EXIT_SUCCESS;
}

/**
 * Ecrit les adresses de blocs de données direct de l'inode jusqu'au maximum possible
 */
static size_t write_inode_direct_data_blocks(struct inode_block *inode, int *addr_blocks, size_t nb_block_data,
                                             size_t nb_datas_to_add, size_t offset) {
    unsigned nb_data_added = 0;

    // On s'arrête à la fin ou au maximum que peut contenir l'inode
    for (unsigned i = nb_block_data; i < MIN(INODE_NB_ADDRESS, nb_block_data + nb_datas_to_add); i++) {
        inode->data.addresses[i] = addr_blocks[offset + nb_data_added];
        nb_data_added++;
    }

    if (nb_data_added > 0) { // On change que si l'inode à changé
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
    }
    return nb_data_added;
}

/**
 * Ecrit les adresses des blocs de données dans les simples
 */
static int write_data_blocks_into_simples(int fd, struct inode_block *inode, int *addr_blocks,
                                          size_t nb_threads_for_sha1, size_t offset, size_t nb_to_add,
                                          size_t nb_data_added, size_t nb_block_data) {
    pthread_t *threads;
    struct address_block *double_block = (struct address_block *)load_block(
        fd, inode->data.double_interaction_block_nb, true, nb_threads_for_sha1,
        &threads); // On load le double block en lecture pour accéder aux blocs simples
    if (double_block == NULL) {
        return EXIT_FAILURE;
    }

    size_t num_simple =
        (nb_block_data + nb_data_added - INODE_NB_ADDRESS) / ADDRESS_BLOCK_LEN; // Numéro courant du bloc simple
    size_t num_data =
        (nb_block_data + nb_data_added - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN; // Numéro courant du bloc de données

    pthread_t *threads_simple = NULL;
    struct address_block *simple_block =
        (struct address_block *)load_block(fd, double_block->address[num_simple], false, nb_threads_for_sha1,
                                           &threads_simple); // On load le bloc simple courant
    if (simple_block == NULL) {
        cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb);
        return EXIT_FAILURE;
    }

    for (unsigned i = 0; i < nb_to_add - nb_data_added; i++) { // Pour le reste de blocs de données à ajouter
        if (i > 0 && num_data % ADDRESS_BLOCK_LEN == 0) {      // Si on doit passer à un nouveau bloc simple
            get_hash_of(simple_block->address, EFFECTIVE_BLOCK_SIZE, simple_block->info.hash);
            cleanup_block(fd, (struct block *)simple_block, double_block->address[num_simple]); // On cleanup l'ancien
            num_simple++; // On change le numéro de simple au prochain
            num_data = 0; // On remet le nombre de donnée à 0
            simple_block = (struct address_block *)load_block(fd, double_block->address[num_simple], false,
                                                              nb_threads_for_sha1, &threads_simple);
            if (simple_block == NULL) {
                cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb);
                return false;
            }
        }
        if (threads_simple != NULL) { // On cleanup les threads de vérification
            cleanup_threads(threads_simple, nb_threads_for_sha1);
            threads_simple = NULL;
        }
        simple_block->address[num_data] =
            addr_blocks[offset + nb_data_added + i]; // On donne le bonne adresse à son bloc simple
        num_data++;                                  // On passe au prochain bloc de données
    }

    get_hash_of(simple_block->address, EFFECTIVE_BLOCK_SIZE, simple_block->info.hash);

    // On cleanup ce qui ne l'est pas encore
    cleanup_block(fd, (struct block *)simple_block, double_block->address[num_simple]);
    cleanup_threads(threads, nb_threads_for_sha1);
    cleanup_block(fd, (struct block *)double_block, inode->data.double_interaction_block_nb);
    return EXIT_SUCCESS;
}

int add_nb_block_data_to_file(int fd, struct inode_block *inode, unsigned nb_to_add) {
    if (nb_to_add == 0) {
        return EXIT_SUCCESS;
    }
    int res = EXIT_FAILURE;
    size_t nb_block_data =
        compute_nb_block_data_with_size(inode->data.size); // Calcule du nombre de bloc de données courant
    bool add_double;                                       // Vrai si on doit ajouter un bloc de double indirection
    size_t nb_simple;                                      // Nombre de bloc d'indirection simple à ajouter
    size_t nb_to_alloc =
        compute_nb_blocks_to_allocate(nb_block_data, nb_to_add, &add_double, &nb_simple); // On calcule tout

    BLOCK_TYPE *types = get_block_types(nb_to_add, add_double, nb_simple); // On récupère les types de blocs à ajouter
    if (types == NULL) {
        return EXIT_FAILURE;
    }
    int *addr_blocks = allocate_allocatable_block_list(
        fd, nb_to_alloc, types); // On alloue les blocs de types et on récupère les adresses
    free(types);
    if (addr_blocks == NULL) {
        return EXIT_FAILURE;
    }

    unsigned idx_addrs = 0; // Index de parcours dans le tableau d'adresses
    if (add_double) {       // On ajoute le double si nécessaire
        inode->data.double_interaction_block_nb = addr_blocks[idx_addrs];
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
        idx_addrs++;
    }
    size_t nb_threads_for_sha1 = 1;
    if (nb_simple > 0 && write_simple_indirection_blocks_into_double(
                             fd, inode, addr_blocks, nb_threads_for_sha1, idx_addrs, nb_simple,
                             nb_block_data) == EXIT_FAILURE) { // On écrit les adresses de blocs simple dans les doubles
        goto cleanup;
    }
    idx_addrs += nb_simple; // On incrémente l'index d'adresses avec le nombre d'indirection simple ajoutées

    unsigned nb_data_added = write_inode_direct_data_blocks(
        inode, addr_blocks, nb_block_data, nb_to_add,
        idx_addrs); // On écrit les adresses de blocs de données qui sont direct à l'inode

    if (nb_data_added == nb_to_add) { // Si on a déjà tout ajouté
        res = EXIT_SUCCESS;
        goto cleanup;
    }
    res = write_data_blocks_into_simples(
        fd, inode, addr_blocks, nb_threads_for_sha1, idx_addrs, nb_to_add, nb_data_added,
        nb_block_data); // On écrit les adresses des blocs de données restants dans les blocs d'indirection simple

cleanup:
    if (res == EXIT_SUCCESS) {
        inode->data.size =
            (nb_block_data + nb_to_add - 1) * EFFECTIVE_BLOCK_SIZE + 1; // Taille minimum du fichier à la fin
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash);
    }
    free(addr_blocks);
    return res;
}

/**
 * Calcule le nombre de bloc d'indirection simple à enlever en fonction du nombre courant de blocs de données et du
 * nombre de blocs de données à enlever
 */
static size_t compute_nb_simple_indirection_to_remove(size_t current_datas, size_t nb_to_remove) {
    size_t before = current_datas <= INODE_NB_ADDRESS
                        ? 0
                        : ((current_datas - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs avant
    size_t after =
        (current_datas - nb_to_remove <= INODE_NB_ADDRESS)
            ? 0
            : ((current_datas - nb_to_remove - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de blocs après
    return before - after;
}

/**
 * Calcule le nombre totale de blocs à enlver en remplissant le booleen si un bloc de double indirection doit être
 * enlevé, et le nombre de bloc d'indirection simple à enlever
 */
static size_t compute_nb_blocks_to_desallocate(size_t nb_block_data, size_t nb_to_remove, bool *remove_double,
                                               size_t *nb_simple_to_remove) {
    *remove_double = nb_block_data > INODE_NB_ADDRESS && nb_block_data - nb_to_remove <= INODE_NB_ADDRESS;
    *nb_simple_to_remove = compute_nb_simple_indirection_to_remove(nb_block_data, nb_to_remove);
    return (*remove_double ? 1 : 0) + *nb_simple_to_remove + nb_to_remove;
}

/**
 * Enlève les blocs de données restant du dernier bloc simple du fichier, en dimimuant le nombre de blocs
 * de données à enlever et en ajoutant les adresses dans la liste en revois le nouvel index d'adresses
 */
static ssize_t remove_remaining_datas_of_simple_block(int fd, struct address_block *double_block, int *addresses,
                                                      size_t nb_block_data, size_t nb_simple,
                                                      size_t nb_simple_to_remove, size_t *nb_datas_to_remove) {
    size_t idx_addrs = 0;
    size_t nb_threads = 1;
    pthread_t *threads = NULL;

    int block_addr = double_block->address[nb_simple - nb_simple_to_remove - 1]; // Pour retenir l'adresse
    struct address_block *simple_block = (struct address_block *)load_block(
        fd, block_addr, false, nb_threads, &threads); // On load le bloc d'indirection simple
    if (simple_block == NULL) {
        return -1;
    }
    int end = ((nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN == 0 || nb_simple_to_remove > 0)
                  ? ADDRESS_BLOCK_LEN
                  : (nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN; // On calcule là où commence la fin du bloc
    int deb = (*nb_datas_to_remove > end) ? 0 : end - *nb_datas_to_remove;  // On calcule en conséquence le début

    cleanup_threads(threads, nb_threads);

    for (unsigned i = deb; i < end; i++) {               // Pour toutes les adresses à enlever sur ce bloc simple
        addresses[idx_addrs] = simple_block->address[i]; // On retiens l'adresse dans la liste
        idx_addrs++;
        simple_block->address[i] = -1; // On passe l'adresse à -1
        (*nb_datas_to_remove)--;
    }

    get_hash_of(simple_block->address, EFFECTIVE_BLOCK_SIZE, simple_block->info.hash); // On update le hash
    cleanup_block(fd, (struct block *)simple_block, block_addr);                       // On cleanup le bloc

    return idx_addrs;
}

/**
 * Enlève les blocs d'indirections simple et leur données associés du bloc double en changeant en même temps le dernier
 * bloc simple, remplis la liste d'adresse avec les adresses à dealloc et renvoie le nouvel index pour cette même
 * adresse
 */
static ssize_t remove_simple_addresses_of_double_block(int fd, struct inode_block *inode, int *addresses,
                                                       size_t nb_block_data, size_t nb_simple_to_remove,
                                                       bool remove_double, size_t *nb_datas_to_remove) {
    size_t idx_addrs = 0;
    size_t nb_simple =
        ((nb_block_data - INODE_NB_ADDRESS - 1) / ADDRESS_BLOCK_LEN) + 1; // Nombre de bloc simple pour le fichier
    size_t double_address =
        inode->data.double_interaction_block_nb; // On retiens l'adresse du bloc d'indirection double
    size_t nb_threads = 1;

    pthread_t *threads = NULL;
    struct address_block *double_block = (struct address_block *)load_block(
        fd, double_address, false, nb_threads, &threads); // On load le bloc d'indirection double
    if (double_block == NULL) {
        return -1;
    }

    if (remove_double) {
        addresses[idx_addrs] = double_address; // On retiens l'adresse pour dealloc le bloc d'indirection double
        idx_addrs++;
        inode->data.double_interaction_block_nb = -1; // On passe l'adresse du bloc d'indirection double de l'inode à -1
        get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash); // On change le hash
    }

    for (unsigned i = nb_simple - nb_simple_to_remove; i < nb_simple;
         ++i) {                                          // Pour tout les blocs d'indirection simple à enlever
        addresses[idx_addrs] = double_block->address[i]; // On retiens l'adresse à dealloc
        idx_addrs++;
        pthread_t *simple_threads = NULL;

        struct address_block *simple_block = (struct address_block *)load_block(
            fd, double_block->address[i], true, nb_threads, &simple_threads); // On load le  bloc d'indirection simple

        unsigned limit = ADDRESS_BLOCK_LEN;
        if (i == nb_simple - 1 && (nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN !=
                                      0) { // Si le premier bloc d'indirection simple en partant de la fin et qu'il
                                           // n'est pas totalement remplit
            limit = (nb_block_data - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN;
        }

        for (unsigned j = 0; j < limit; ++j) { // Pour tout les blocs de données du bloc d'indirection simple à enlever
            addresses[idx_addrs] = simple_block->address[j]; // On retiens l'adresse du bloc de données
            idx_addrs++;
            (*nb_datas_to_remove)--; // On décrémente le nombre de blocs de données à enlever
        }

        cleanup_threads(simple_threads, nb_threads);
        cleanup_block(fd, (struct block *)simple_block, double_block->address[i]);
        double_block->address[i] = -1; // On enlève l'adresse du bloc d'indirection simple
    }

    cleanup_threads(threads, nb_threads);

    if (nb_simple_to_remove > 0) { // Si on a enlevé des blocs d'indirection simple
        get_hash_of(double_block->address, EFFECTIVE_BLOCK_SIZE,
                    double_block->info.hash); // On update le hash du bloc double
    }

    if (*nb_datas_to_remove > 0 &&
        nb_simple_to_remove <
            nb_simple) { // Si il reste des blocs à enlever et qu'il reste des blocs d'indirection simple
        idx_addrs += remove_remaining_datas_of_simple_block(fd, double_block, addresses + idx_addrs, nb_block_data,
                                                            nb_simple, nb_simple_to_remove, nb_datas_to_remove);
    }

    cleanup_block(fd, (struct block *)double_block, double_address); // On cleanup le bloc double loead
    return idx_addrs;
}

/**
 * Enlève les blocs d'adresses de l'inode directement, en donnant les adresses dans la liste d'adresses
 * et en revoyant le nouveau indice d'index de cette liste
 */
static ssize_t remove_inode_direct_addresses(struct inode_block *inode, int *addresses, size_t nb_block_data,
                                             size_t nb_to_remove) {
    size_t idx_addrs = 0;
    size_t end = nb_block_data <= INODE_NB_ADDRESS
                     ? nb_block_data
                     : INODE_NB_ADDRESS; // On calcule la limite des adresses à enlever de l'inode

    for (unsigned i = end - nb_to_remove; i < end; i++) { // Pour toutes les adresses à enlever
        addresses[idx_addrs] = inode->data.addresses[i];  // On la retiens dans la liste
        idx_addrs++;
        inode->data.addresses[i] = -1; // On update l'adresse à -1
    }
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash); // On change le hash
    return idx_addrs;
}

/**
 * Renvoie la liste des adresses de blocs à désallouer
 */
static int *get_addresses_to_desallocate(int fd, struct inode_block *inode, size_t nb_block_data, size_t nb_to_remove,
                                         bool remove_double, size_t nb_simple_to_remove, size_t nb_to_desalloc) {
    int *addresses = malloc(sizeof(int) * nb_to_desalloc); // On alloue une liste d'adresses
    if (!addresses) {
        fprintf(stderr, "Error when malloc addresses to desallocate.\n");
        return NULL;
    }
    size_t idx_addrs = 0;                     // Index de l'adresse
    size_t nb_datas_to_remove = nb_to_remove; // Nombre de blocs de données restant à enlever

    if (nb_block_data > INODE_NB_ADDRESS) {
        // On enlève d'abord les blocs d'indirection simple des double, ainsi que leur blocs de données
        ssize_t res = remove_simple_addresses_of_double_block(fd, inode, addresses + idx_addrs, nb_block_data,
                                                              nb_simple_to_remove, remove_double, &nb_datas_to_remove);
        if (res == -1) {
            free(addresses);
            return NULL;
        }
        // On augmente l'index avec le nombre de blocs déjà mis
        idx_addrs += res;
    }
    if (nb_datas_to_remove > 0) {
        // On enlève enfin les blocs données de l'inode directement
        ssize_t res = remove_inode_direct_addresses(inode, addresses + idx_addrs, nb_block_data, nb_datas_to_remove);
        if (res == -1) {
            free(addresses);
            return NULL;
        }
        idx_addrs += res; // On augmente encore l'index
    }
    return addresses;
}

int remove_nb_block_data_of_file(int fd, struct inode_block *inode, size_t nb_to_remove) {
    if (nb_to_remove == 0) { // Si rien à enlevé
        return EXIT_SUCCESS;
    }
    size_t nb_block_data =
        compute_nb_block_data_with_size(inode->data.size); // Calcule du nombre de bloc de données courant
    if (nb_block_data < nb_to_remove) { // Si il y a plus de blocs à enlever que de blocs de données
        fprintf(stderr, "Cannot remove more data blocks than the file have.\n");
        return EXIT_FAILURE;
    }
    // On calcule les données nécessaires pour retirer les blocs
    bool remove_double;
    size_t nb_simple_to_remove;
    size_t nb_to_desalloc = compute_nb_blocks_to_desallocate(nb_block_data, nb_to_remove, &remove_double,
                                                             &nb_simple_to_remove); // On calcule tout

    // On récupère les adresses
    int *adresses_to_desalloc = get_addresses_to_desallocate(fd, inode, nb_block_data, nb_to_remove, remove_double,
                                                             nb_simple_to_remove, nb_to_desalloc);
    if (adresses_to_desalloc == NULL) {
        return EXIT_FAILURE;
    }
    qsort(adresses_to_desalloc, nb_to_desalloc, sizeof(int), compare_ints); // On trie les adresses pour les désallouer
    int res = deallocate_allocatable_blocks(fd, adresses_to_desalloc, nb_to_desalloc); // On désalloue les blocs
    free(adresses_to_desalloc);

    inode->data.size =
        (nb_block_data - nb_to_remove) * EFFECTIVE_BLOCK_SIZE; // On augment au nombre maximum de données du bloc
    get_hash_of(&inode->data, EFFECTIVE_BLOCK_SIZE, inode->info.hash); // On change le hash
    return res;
}

int *get_nb_last_data_blocks_addresses_of_file(int fd, const struct inode_block *inode, size_t nb) {
    size_t nb_datas = compute_nb_block_data_with_size(inode->data.size); // Nombre de blocs de données du fichier
    if (nb_datas < nb) {                                                 // Si il y a moins de blocs que demandé
        fprintf(stderr, "Cannot get more last data blocks than the file have.\n");
        return NULL;
    }
    int *addresses = malloc(sizeof(int) * nb); // On alloue le nombre d'adresses nécessaires
    if (addresses == NULL) {
        fprintf(stderr, "Error when allocating addresses\n");
        return NULL;
    }
    size_t idx_addrs = 0;                // Index de l'adresse
    size_t idx_of_block = nb_datas - nb; // Index du bloc

    for (unsigned i = idx_of_block; i < MIN(INODE_NB_ADDRESS, nb_datas); i++) { // Pour tout les blocs de l'inode
        addresses[idx_addrs] = inode->data.addresses[i];                        // On sauvegarde l'adresse
        idx_of_block++;                                                         // On augmente l'indice de bloc
        idx_addrs++;                                                            // On augmente l'indice d'adresse
    }
    if (idx_addrs == nb) { // Si on a déjà pris tout les blocs
        return addresses;
    }
    pthread_t *threads = NULL;
    size_t nb_threads = 1;

    size_t idx_in_double =
        (idx_of_block - INODE_NB_ADDRESS) / ADDRESS_BLOCK_LEN; // L'index dans le bloc d'indirection double
    struct address_block *double_block =
        (struct address_block *)load_block(fd, inode->data.double_interaction_block_nb, true, nb_threads,
                                           &threads); // On load le bloc d'indirection double
    if (double_block == NULL) {
        goto cleanup;
    }
    cleanup_threads(threads, nb_threads);
    struct address_block *simple_block = NULL; // Bloc d'indirection simple
    for (; idx_addrs < nb; idx_addrs++) {      // Pour toutes les adresses à sauvegarder restantes
        size_t idx_in_simple =
            (idx_of_block - INODE_NB_ADDRESS) % ADDRESS_BLOCK_LEN; // L'index du bloc d'indirection simple
        if (idx_in_simple == 0 || simple_block == NULL) {          // Si nouveau bloc d'indirection simple à load
            if (simple_block != NULL) {
                // On unload le précédent
                cleanup_threads(threads, nb_threads);
                cleanup_block(fd, (struct block *)simple_block, double_block->address[idx_in_double]);
                idx_in_double++; // On augment l'indice dans le bloc d'indirection double
            }
            simple_block =
                (struct address_block *)load_block(fd, double_block->address[idx_in_double], true, nb_threads,
                                                   &threads); // On reload un nouveau bloc d'indirection simple
        }
        addresses[idx_addrs] = simple_block->address[idx_in_simple]; // On sauvegarde l'adresse voulue
        idx_of_block++;                                              // On incrémente l'index de bloc
    }
    cleanup_threads(threads, nb_threads);
    cleanup_block(fd, (struct block *)simple_block, double_block->address[idx_in_double]);
    return addresses;

cleanup:
    free(addresses);
    return NULL;
}
