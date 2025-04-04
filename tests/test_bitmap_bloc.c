#include "../src/structures/bitmap_bloc.h"
#include "../src/structures/bloc_info.h"
#include "test.h"

#define NB_CASES 1

void test_size_bitmap_bloc(test_info *);

test_info *test_bitmap_bloc() {
    test_case cases[NB_CASES] = {QUICK_CASE("Verify size", test_size_bitmap_bloc)};
    return cinta_run_cases("Bitmap bloc tests", cases, NB_CASES);
}

void test_size_bitmap_bloc(test_info *info) {
    CINTA_ASSERT_INT(sizeof(struct bitmap_bloc), sizeof(struct bloc_info) + EFFECTIVE_BLOC_SIZE, info);
}
