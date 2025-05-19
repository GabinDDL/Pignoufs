#include <stdlib.h>

#include "run/command_parser.h"
#include "run/command_runner.h"

int main(int argc, const char *argv[]) {
    struct command *command = parse_command(argc, argv);
    if (command == NULL) {
        return EXIT_FAILURE;
    }
    int res_run = run_command(command);
    free_command(command);
    return res_run;
}
