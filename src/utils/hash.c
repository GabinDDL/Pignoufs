#include "hash.h"
#include <openssl/sha.h>
#include <stdio.h>

void get_hash_of(const void *to_hash, size_t size, unsigned char hash[SHA_DIGEST_LENGTH]) {
    SHA1(to_hash, size, hash);
}

void print_hash(const unsigned char hash[SHA_DIGEST_LENGTH]) {
    // Affichage de l'hexa
    for (int i = 0; i < SHA_DIGEST_LENGTH; i++) {
        printf("%02x", (unsigned int)hash[i]);
    }
    printf("\n");
}
