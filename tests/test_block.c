#include "../src/structures/block.h"
#include "../src/structures/block_info.h"
#include "test.h"

#define NB_CASES 1

void test_size_block(test_info *);

test_info *test_block() {
    test_case cases[NB_CASES] = {QUICK_CASE("Verify size", test_size_block)};
    return cinta_run_cases("Block tests", cases, NB_CASES);
}

void test_size_inode_block(test_info *info) {
    CINTA_ASSERT_INT(sizeof(struct block), sizeof(struct block_info) + EFFECTIVE_BLOCK_SIZE, info);
}
