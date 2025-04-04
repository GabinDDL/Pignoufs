#include "test.h"

#define TEST_NUM 4

test tests[TEST_NUM] = {test_address_bloc, test_bitmap_bloc, test_inode_bloc, test_super_bloc};

int main(int argc, char *argv[]) {
    return cinta_main(argc, argv, tests, TEST_NUM);
}
