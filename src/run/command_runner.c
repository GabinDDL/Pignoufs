#include "command_runner.h"

int run_command(struct command *command) {
    if (command == NULL) {
        perror("Cannot run null command");
        return EXIT_FAILURE;
    }
    int fd;
    struct inode_block_with_address *inodewa;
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
            fd = open(command->container_path, O_RDWR);
            inodewa = get_inode_of_container(fd, command->args[0], true, true);
            if (inodewa != NULL) {
                cleanup_inode_block_with_address(fd, inodewa);
            }
            return EXIT_FAILURE;
        case Rm:
            fd = open(command->container_path, O_RDWR);
            inodewa = get_inode_of_container(fd, command->args[0], false, false);
            if (inodewa != NULL) {
                add_nb_block_data_to_file(fd, inodewa->inode, atoi(command->args[1]));
                cleanup_inode_block_with_address(fd, inodewa);
            } else {
                printf("Test\n");
            }
            return EXIT_FAILURE;
        case Lock:
            fd = open(command->container_path, O_RDWR);
            inodewa = get_inode_of_container(fd, command->args[0], false, false);
            if (inodewa != NULL) {
                remove_nb_block_data_of_file(fd, inodewa->inode, atoi(command->args[1]));
                cleanup_inode_block_with_address(fd, inodewa);
            } else {
                printf("Test\n");
            }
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
