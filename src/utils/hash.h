#ifndef HASH_H
#define HASH_H

#include <openssl/sha.h>

/**
 * Fills hash with SHA-1 of data to be hashed
 */
void get_hash_of(void *to_hash, size_t size, unsigned char hash[SHA_DIGEST_LENGTH]);

/**
 * Print hash in hexadecimal
 */
void print_hash(unsigned char hash[SHA_DIGEST_LENGTH]);

#endif // HASH_H
