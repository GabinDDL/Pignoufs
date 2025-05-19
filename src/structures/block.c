#include "block.h"

#include "../utils/hash.h"

#include <stdio.h>
#include <stdlib.h>

int verify_sha1(const struct block *blck) {
    unsigned char hash[SHA_DIGEST_LENGTH];
    get_hash_of(&blck->data, EFFECTIVE_BLOCK_SIZE, hash);

    for (size_t i = 0; i < SHA_DIGEST_LENGTH; i++) { // Compare les 2 SHA1
        if (hash[i] != blck->info.hash[i]) {
            fprintf(stderr, "A block in the system file is corrupted\n");
            return EXIT_FAILURE;
        }
    }
    return EXIT_SUCCESS;
}

void update_sha1(struct block *blck) {
    get_hash_of(&blck->data, EFFECTIVE_BLOCK_SIZE, blck->info.hash);
}
