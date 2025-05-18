#ifndef CONTAINER_H
#define CONTAINER_H

#include "../structures/allocatable_block.h"
#include "../structures/bitmap_block.h"
#include "../structures/block.h"
#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"
#include "../utils/int_utils.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define NB_THREAD_CAN_USE 4

/**
 * Structure d'une inode avec une adresse et si elle est destinée à être lue ou écrite
 */
struct inode_block_with_address {
    struct inode_block *inode;
    int addr;
    bool is_read;
    bool is_block_locked;
    bool is_file_locked;
};

/**
 * Initialise le conteneur dans le fichier régulier à path, avec le nombre d'inodes et de blocs allouables
 */
int init_container(char *path, int32_t nb_inodes, int32_t nb_allocatable);

/**
 * Monte le conteneur pour les sémaphores destinés à verrouiller les blocs si mount à true
 * Démonte les sémaphores sinon
 */
int manage_container_mount(int fd, bool mount);

/**
 * Alloue une liste de blocs allouables de taille size et renvoie les adresses
 */
int *allocate_allocatable_block_list(int fd, size_t size, BLOCK_TYPE *types);

/**
 * Désalloue une liste de blocs allouables si celle-ci est triée et les adresses valides
 * et si elles le sont, désalloue celles qui sont non libres
 */
int deallocate_allocatable_blocks(int fd, int *block_addrs, size_t size);

/**
 * Renvoie l'inode de nom name, la crée si elle n'existe pas déjà et si can_create, en la verrouillant en fonction
 * de to_read : si true en lecture, si false en écriture, lock ou non les blocs selon lock_blocks, et lock le fichier
 * ou non selon lock_file
 * La fonction renverra une erreur si can_create et !lock_blocks
 */
struct inode_block_with_address *get_inode_of_container(int fd, const char *name, bool can_create, bool to_read,
                                                        bool lock_blocks, bool lock_file);

/**
 * Nettoie la structure d'inode en l'unlockant en même temps
 */
void cleanup_inode_block_with_address(int fd, struct inode_block_with_address *inodewa);

/**
 * Renvoie le descripteur du conteneur ouvert en lecture
 */
int open_container_to_read(char *path);

/**
 * Renvoie le descripteur du conteneur ouvert en lecture et en écriture
 */
int open_container_to_read_write(char *path);

/**
 * Ecrit toutes les données du fichier donné en argument si il est valide dans l'inode
 * si c'est possible
 */
int write_data_file_into_inode(int fd, const char *fic, struct inode_block *inode);

/**
 * Ecrit toutes les données de l'inode donnée en argument dans le fichier si il est
 * valide
 */
int write_data_inode_into_file(int fd, const char *fic, struct inode_block *inode);

/**
 * Ecrit toutes les données de l'inode donnée en argument dans l'autre inode donnée en argument
 */
int write_data_inode_into_inode(int fd, struct inode_block *to_read, struct inode_block *to_write);

/**
 * Ecrit les données de l'entrée standard dans l'inode donnée en argument, avec la possibilité d'overwrite
 */
int write_input_into_inode(int fd, struct inode_block *inode, bool overwrite);

/**
 * Ajoute toutes les données du fichier donné en argument si il est valide dans l'inode
 * si c'est possible
 */
int add_data_file_into_inode(int fd, const char *fic, struct inode_block *inode);

/**
 * Renvoie le nombre d'inodes alloués en plus d'initialiser leur liste
 */
int list_inodes(int fd, struct inode_block_with_address ***out_list, int32_t *nb_bitmaps, char **list_args, int size);

/**
 * Affichage de toutes les données de l'inode donnée en argument
 */
int print_inode_block(int fd, struct inode_block *inode);

/**
 * Retourne le superblock du conteneur
 */
struct super_block *get_super_block_to_read(int fd);

/**
 * Cleanup le superblock donné en argument en l'unlockant en même temps
 */
void cleanup_super_block(int fd, struct super_block *sp);

/**
 * Donne le nombre d'octets de données libres :
 * - Le nombre d'octets des blocs de données libres
 * - Le nombre d'octets non utilisés des blocs de données d'inodes
 */
ssize_t get_nb_free_byte_of_container(int fd);

/**
 * Supression des inodes donnés en argument
 */
void remove_inodes(int fd, char **files, int size);

/**
 * Change les droits des fichiers dont le nom est dans la liste
 */
int change_rights(int fd, char **list, bool read, bool changed_read, bool write, bool changed_write, int size);

/**
 * Vérifie si le conteneur est valide en faisant plusieurs vérifications comme
 * la vérification de SHA-1 ou du type des blocs
 *
 * Renvoie EXIT_FAILURE si ne réussis pas
 */
int verify_container(int fd);

#endif // CONTAINER_H
