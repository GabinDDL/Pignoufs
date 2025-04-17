#ifndef TEST_H
#define TEST_H

#include "../cinta/cinta.h"

test_info *test_allocatable_block();
test_info *test_block();
test_info *test_bitmap_block();
test_info *test_inode_block();
test_info *test_super_block();
test_info *test_command_parser();

#endif // TEST_H
