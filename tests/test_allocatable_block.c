#include "../src/structures/allocatable_block.h"
#include "../src/structures/block_info.h"
#include "test.h"

#define NB_CASES 3

void test_size_allocatable_block(test_info *);
void test_size_address_block(test_info *);
void test_size_data_block(test_info *);

test_info *test_allocatable_block() {
    test_case cases[NB_CASES] = {
        QUICK_CASE("Verify size allocatable block", test_size_allocatable_block),
        QUICK_CASE("Verify size address block", test_size_address_block),
        QUICK_CASE("Verify size data block", test_size_data_block),
    };
    return cinta_run_cases("Allocatable block tests", cases, NB_CASES);
}

void test_size_allocatable_block(test_info *info) {
    CINTA_ASSERT_INT(sizeof(struct allocatable_block), sizeof(struct block_info) + EFFECTIVE_BLOCK_SIZE, info);
}

void test_size_address_block(test_info *info) {
    CINTA_ASSERT_INT(sizeof(struct address_block), sizeof(struct block_info) + EFFECTIVE_BLOCK_SIZE, info);
}

void test_size_data_block(test_info *info) {
    CINTA_ASSERT_INT(sizeof(struct data_block), sizeof(struct block_info) + EFFECTIVE_BLOCK_SIZE, info);
}
