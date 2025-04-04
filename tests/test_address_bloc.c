#include "../src/structures/address_bloc.h"
#include "../src/structures/bloc_info.h"
#include "test.h"

#define NB_CASES 1

void test_size_address_bloc(test_info *);

test_info *test_address_bloc() {
    test_case cases[NB_CASES] = {QUICK_CASE("Verify size", test_size_address_bloc)};
    return cinta_run_cases("Address bloc tests", cases, NB_CASES);
}

void test_size_address_bloc(test_info *info) {
    CINTA_ASSERT_INT(sizeof(struct address_bloc), sizeof(struct bloc_info) + EFFECTIVE_BLOC_SIZE, info);
}
