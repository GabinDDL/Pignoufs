#include "container/container.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char *argv[]) {
    if (argc != 4) {
        perror("Error with the number of arguments.");
        return EXIT_FAILURE;
    }
    return init_container(argv[1], atoi(argv[2]), atoi(argv[3]));
}
