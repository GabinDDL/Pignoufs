#ifndef INODE_BLOCK_H
#define INODE_BLOCK_H

#include "../utils/hash.h"
#include "../utils/int_utils.h"
#include "block_info.h"

#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define INODE_NAME_LEN 256
#define INODE_NB_ADDRESS 900
#define INODE_EXTENSION_SIZE 120
#define MAX_INODE_SIZE 4003600000

struct inode_block_data {
    uint32_t flags;
    uint32_t size;
    uint32_t creation_date;
    uint32_t last_access_date;
    uint32_t last_modification_date;
    char name[INODE_NAME_LEN];
    int addresses[INODE_NB_ADDRESS];
    uint32_t double_interaction_block_nb;
    uint8_t extension[INODE_EXTENSION_SIZE];
};

struct inode_block {
    struct inode_block_data data;
    struct block_info info;
};

/*
 * Retourne la valeur d'initialisation d'un bloc d'inode libre
 */
struct inode_block *get_init_free_inode_block();

/**
 * Mise en place d'un inode désalloué
 */
int set_dealloc_file_inode_block(struct inode_block *i);

/*
 * Retourne la valeur des flags correspondant aux arguments
 */
uint32_t get_flags(bool right_read, bool right_write, bool lock_read, bool lock_write, bool is_file);

/*
 * Modifie le nom de l'inode
 */
int change_name_file(struct inode_block *i, const char *name);

/*
 * Mise en place d'un inode de fichier alloué
 */
int set_init_file_inode_block(struct inode_block *i, uint32_t flags, const char *name);

/*
 * Mise en place des dates de dernier accès de l'inode
 */
int set_last_access_date_inode_block(struct inode_block *i);

/*
 * Mise en place des dates de dernier modification de l'inode
 */
int set_last_modification_date_inode_block(struct inode_block *i);

/*
 * Change le nom du fichier du blocs si il a le bon format
 */
int change_name_file(struct inode_block *inode, const char *name);

/*
 * Change les flags du bloc
 */
int set_flags_inode_block(struct inode_block *i, uint32_t flags);

/*
 * Initialise le sémaphore d'écriture de l'inode
 */
int init_write_semaphore(struct inode_block *i);

/*
 * Détruit le sémaphore d'écriture de l'inode
 */
int destroy_write_semaphore(struct inode_block *i);

/**
 * Attend en lecture le fichier en augmentant le nombre de lecteurs
 */
void wait_read(struct inode_block *i);

/**
 * Signale en lecture en laissant la place au prochain arrivant
 */
void signal_read(struct inode_block *i);

/**
 * Attend en écriture
 */
void wait_write(struct inode_block *i);

/**
 * Signale en écriture en laissant la place au prochain arrivant
 */
void signal_write(struct inode_block *i);

/**
 * Change le flag du lock pour read en fonction de to_lock
 */
void change_lock_to_read(struct inode_block *i, bool to_lock);

/**
 * Change le flag du lock pour write en fonction de to_lock
 */
void change_lock_to_write(struct inode_block *i, bool to_lock);

/**
 * Retourne true si le fichier est un fichier existant
 */
bool is_existing_file(struct inode_block *i);

/**
 * Retourne true si le fichier possède des droits de lecture
 */
bool have_right_to_read(struct inode_block *i);

/**
 * Retourne true si le fichier possède des droits d'écriture
 */
bool have_right_to_write(struct inode_block *i);

/**
 * Retourne true si le fichier correspond au nom donné
 */
bool is_same_name_file(struct inode_block *i, const char *name);

/**
 * Retourne true si c'est un nom de fichier du système
 */
bool is_system_name_file(const char *name);

/**
 * Retourne si le verrou est en écriture de verrou
 */
bool get_lock_read(struct inode_block *inode);

/**
 * Retourne si le verrou est en écriture de verrou
 */
bool get_lock_write(struct inode_block *inode);

/**
 * Retourne si presence de droit en écriture
 */
bool get_rights_read(struct inode_block *inode);

/**
 * Retourne si presence de droit en lecture
 */
bool get_rights_write(struct inode_block *inode);

#endif // INODE_BLOC_H
