#ifndef CONTAINER_BLOCK_MANAGEMENT_H
#define CONTAINER_BLOCK_MANAGEMENT_H

#include "container_allocation.h"
#include "container_load.h"
#include "container_utils.h"

/**
 * Calcule le nombre de block d'un fichier pour une taille donnée
 */
size_t compute_nb_block_data_with_size(size_t size);

/**
 * Ajoute un certain nombre de block de données à un fichier si c'est possible (l'inode doit être lock en écriture)
 * La taille du fichier est mise à la taille minimum du fichier avec ces blocs
 */
int add_nb_block_data_to_file(int fd, struct inode_block *inode, unsigned nb_to_add);

/**
 * Enlève nb bloc de données du fichier donné
 * La taille du fichier est mise au maximum qu'il peut contenir maintenant
 */
int remove_nb_block_data_of_file(int fd, struct inode_block *inode, size_t nb_to_remove);

/**
 * Retourne les nb dernieres adresses de blocs de données du fichier donné en argument
 */
int *get_nb_last_data_blocks_addresses_of_file(int fd, struct inode_block *inode, size_t nb);

#endif // CONTAINER_BLOCK_MANAGEMENT_H
