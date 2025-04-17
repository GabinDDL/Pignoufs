#include "command_runner.h"

int run_command(struct command *command) {
    if (command == NULL) {
        perror("Cannot run null command");
        return EXIT_FAILURE;
    }
    switch (command->command_type) {
        case Help:
            return help_cmd(command);
        case Mkfs:
            return mkfs_cmd(command);
        case Ls:
            perror("TODO ls command");
            return EXIT_FAILURE;
        case Df:
            perror("TODO df command");
            return EXIT_FAILURE;
        case Cp:
            perror("TODO cp command");
            return EXIT_FAILURE;
        case Rm:
            perror("TODO rm command");
            return EXIT_FAILURE;
        case Lock:
            perror("TODO lock command");
            return EXIT_FAILURE;
        case Chmod:
            perror("TODO chmod command");
            return EXIT_FAILURE;
        case Cat:
            perror("TODO cat command");
            return EXIT_FAILURE;
        case Input:
            perror("TODO input command");
            return EXIT_FAILURE;
        case Add:
            perror("TODO add command");
            return EXIT_FAILURE;
        case AddInput:
            perror("TODO addinput command");
            return EXIT_FAILURE;
        case Fsck:
            perror("TODO fsck command");
            return EXIT_FAILURE;
        case Mount:
            return mount_cmd(command);
        case Unmount:
            return unmount_cmd(command);
        default:
            perror("Unknown command");
            return EXIT_FAILURE;
    }
}
