#ifndef HASH_H
#define HASH_H

#include <openssl/sha.h>

/**
 * Remplie hash avec le SHA-1 des données à hasher
 */
void get_hash_of(void *to_hash, size_t size, unsigned char hash[SHA_DIGEST_LENGTH]);

/**
 * Affiche le hash en hexadécimal
 */
void print_hash(unsigned char hash[SHA_DIGEST_LENGTH]);

#endif // HASH_H
