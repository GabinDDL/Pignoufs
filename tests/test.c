#include "test.h"

#define TEST_NUM 6

test tests[TEST_NUM] = {test_block,       test_allocatable_block, test_bitmap_block,
                        test_inode_block, test_super_block,       test_command_parser};

int main(int argc, char *argv[]) {
    return cinta_main(argc, argv, tests, TEST_NUM);
}
