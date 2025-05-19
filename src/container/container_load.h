#ifndef CONTAINER_LOAD_H
#define CONTAINER_LOAD_H

#include "../structures/allocatable_block.h"
#include "../structures/bitmap_block.h"
#include "../structures/block.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"
#include "container_lock.h"

#include <errno.h>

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
 * Cleanup le load du bitmap block donné
 */
void cleanup_bitmap_block(int fd, struct bitmap_block *bitmap, size_t block_index);

/**
 * Load le bitmap avec son index en le vérifiant en changeant threads par son thread de vérification
 */
struct bitmap_block *load_bitmap_block(int fd, size_t index, bool to_read, unsigned nb_threads, pthread_t **threads);

/**
 * Cleanup le load de l'inode block donné
 */
void cleanup_inode_block(int fd, struct inode_block *inode, size_t block_index, size_t nb_bitmaps);

/**
 * Load l'inode avec son index en le vérifiant en changeant threads par son thread de vérification
 */
struct inode_block *load_inode_block(int fd, size_t index, bool to_read, size_t nb_bitmaps, unsigned nb_threads,
                                     pthread_t **threads);

/**
 * Cleanup le load de l'inode block donné
 */
void cleanup_super_block(int fd, struct super_block *sp);

/**
 * Load le superblock en le vérifiant en changeant threads par son thread de vérification
 */
struct super_block *load_super_block(int fd, bool to_read, unsigned nb_threads, pthread_t **threads);

/**
 * Retourne le superblock du conteneur
 */
struct super_block *get_super_block_to_read(int fd);

/**
 * Cleanup le load du block allouable donné
 */
void cleanup_allocatable_block(int fd, struct allocatable_block *b, size_t idx, size_t nb_bitmaps, size_t nb_inodes);

/**
 * Load le block allouable avec son index en le vérifiant en changeant threads par son thread de vérification
 */
struct allocatable_block *load_allocatable_block(int fd, size_t idx, bool to_read, size_t nb_bitmaps, size_t nb_inodes,
                                                 unsigned nb_threads, pthread_t **threads);

/**
 * Cleanup le load du block donné
 */
void cleanup_block(int fd, struct block *b, size_t addr);

/**
 * Load le block avec son adresse en le vérifiant en changeant threads par son thread de vérification
 */
struct block *load_block(int fd, size_t addr, bool to_read, unsigned nb_threads, pthread_t **threads);

/**
 * Nettoie la structure d'inode en l'unlockant en même temps
 */
void cleanup_inode_block_with_address(int fd, struct inode_block_with_address *inodewa);

/**
 * Renvoie si il existe, l'inode du ficher de nom "name" en parcourant les inodes
 * et renvoie cet inode avec son adresse, et lock en lecture ou en écriture sur
 * les 2 systèmes de lock en fonction de to_read, et en lockant l'inode
 *
 * Le superblock doit être lock en lecture au moins pour être sûr que le nombre de fichier
 * ne change pas entre temps
 */
struct inode_block_with_address *get_inode_block(int fd, const char *name, struct super_block *sp, bool to_read,
                                                 bool lock_blocks, bool lock_file);

/**
 * Charge et verrouille les nb premiers blocs du conteneur
 */
struct block *load_nb_first_blocks(int fd, unsigned nb_blocks);

/**
 * Cleanup les nb premiers blocs du conteneur chargés
 */
void cleanup_nb_first_blocks(int fd, struct block *blocks, unsigned nb_blocks);

#endif // CONTAINER_LOAD_H
