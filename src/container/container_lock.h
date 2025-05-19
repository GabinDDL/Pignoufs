#ifndef CONTAINER_LOCK_H
#define CONTAINER_LOCK_H

#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

#include "../structures/block_info.h"
#include "../structures/inode_block.h"
#include "../structures/super_block.h"
#include "container_sha1.h"
#include "container_utils.h"

/**
 * Verrouille une rangée de blocs à une place et d'une taille donnée, en lecture si is_read
 * ou en écriture sinon
 */
int lock_block_range(int fd, bool is_read, size_t place, size_t size);

/**
 * Déverrouille une rangée de blocs à une place et d'une taille donnée, en lecture si is_read
 * ou en écriture sinon
 */
int unlock_block_range(int fd, size_t place, size_t size);

/**
 * Monte le conteneur pour les sémaphores destinés à verrouiller les blocs si mount à true
 * Démonte les sémaphores sinon
 */
int manage_container_mount(int fd, bool mount);

#endif // CONTAINER_LOCK_H
