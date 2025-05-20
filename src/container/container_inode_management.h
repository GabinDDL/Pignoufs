#ifndef CONTAINER_INODE_MANAGEMENT_H
#define CONTAINER_INODE_MANAGEMENT_H

#include "container_load.h"

/**
 * Renvoie l'inode de nom name, la crée si elle n'existe pas déjà et si can_create, en la verrouillant en fonction
 * de to_read : si true en lecture, si false en écriture, lock ou non les blocs selon lock_blocks, et lock le fichier
 * ou non selon lock_file
 * La fonction renverra une erreur si can_create et !lock_blocks
 */
struct inode_block_with_address *get_inode_of_container(int fd, const char *name, bool can_create, bool to_read,
                                                        bool lock_blocks, bool lock_file);

/**
 * Renvoie le nombre d'inodes alloués en plus d'initialiser leur liste
 */
int list_inodes(int fd, struct inode_block_with_address ***out_list, int32_t *nb_bitmaps, char **list_args, int size);

/**
 * Supression des inodes donnés en argument
 */
void remove_inodes(int fd, char **files, int size);

/**
 * Change les droits des fichiers dont le nom est dans la liste
 */
int change_rights(int fd, char **list, bool read, bool changed_read, bool write, bool changed_write, int size);

int print_inodes_by_name(int fd, bool flags, int index_start, int index_end, char **list);

int print_inodes_by_date(int fd, bool creation_time, bool access_time, bool modification_time, int index_start,
                         int index_end, char **list);

int print_inodes_by_size(int fd, bool supSize, bool infSize, int index_start, int index_end, char **list);

#endif // CONTAINER_INODE_MANAGEMENT_H
