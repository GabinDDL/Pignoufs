#include "test.h"

#define TEST_NUM 4

test tests[TEST_NUM] = {test_address_block, test_bitmap_block, test_inode_block, test_super_block};

int main(int argc, char *argv[]) {
    return cinta_main(argc, argv, tests, TEST_NUM);
}
