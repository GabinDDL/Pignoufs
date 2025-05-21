#include "help.h"

#include <stdio.h>

/**
 * Print l'aide des commandes de pignoufs
 */
static void print_help() {
    printf("\033[1m*- COMMANDS HELP -*\033[0m\n\n\n");
    printf("- \033[1mmkfs fsname nb_i nb_a\033[0m : creates a new file system, stored in the container (regular "
           "file) "
           "fsname with nb i inodes (all empty) and nb a allocatable blocks (also all empty).\n\n");
    printf("- \033[1mls fsname\033[0m [\033[1m-l\033[0m] [\033[1m-t\033[0m] : Display the names of all files stored in "
           "the filesystem \033[1mfsname\033[0m.\n\n"
           "  \033[1mls fsname -l\033[0m\n"
           "      Display detailed information for each file, in order:\n"
           "        - rights (read/write),\n"
           "        - locks (read/write),\n"
           "        - size,\n"
           "        - creation date,\n"
           "        - last access date,\n"
           "        - last modification date,\n"
           "        - name.\n\n"
           "  \033[1mls fsname -t\033[0m\n"
           "      Sort the output by last modification date.\n\n");

    printf(
        "- \033[1mdf fsname\033[0m : displays the number of free 4kio blocks if no argument given, container size if "
        "\033[1m-s\033[0m given, number of blocks if \033[1m-nbb\033[0m given, number of inodes if \033[1m-nbi\033[0m "
        "given, number of allocatable blocks \033[1m-nba\033[0m given, number of files if \033[1m-nbf\033[0m given, or "
        "number of free bytes (data blocks + unused file data) if \033[1m-nbd\033[0m given.\n\n");
    printf(
        "- \033[1mcp fsname file1 file2\033[0m : makes internal copies, or between the machine's file system "
        "and pignoufs. A pignoufs name will always be preceded by a double slash (/). If no named file exists for the "
        "file to which the information is to be copied, a new file is created. Otherwise, it is overwritten.\n\n");
    printf("- \033[1mrm fsname file\033[0m : deletes the file named \033[1mfile\033[0m if it exists.\n\n");
    printf("- \033[1mlock fsname //file (r or w)\033[0m : attempts to lock the file named \033[1m//file\033[0m, "
           "in read and write mode respectively, without doing anything else and without releasing the lock until by "
           "pressing a keyboard key..\n\n");
    printf("- \033[1mchmod fsname file\033[0m : sets rights to read, \033[1m-r\033[0m removes them, and "
           "\033[1m+w\033[0m \033[1m-w\033[0m for writing.\n\n");
    printf("- \033[1mcat fsname //file\033[0m : displays the file named \033[1m//file\033[0m on standard "
           "output.\n\n");
    printf("- \033[1minput fsname //file\033[0m : reads the standard input and writes it to the file named "
           "\033[1m//file\033[0m, overwriting it if necessary.\n\n");
    printf("- \033[1madd fsname file1 //file2\033[0m : adds the regular file \033[1mfile1\033[0m to the queue of "
           "the file \033[1mfile2\033[0m "
           "in the fsname file system, just as \033[1mcat file1 >> file2\033[0m would between two regular files.\n\n");
    printf("- \033[1maddinput fsname //file\033[0m : reads the standard input and writes it to the file named "
           "\033[1m//file\033[0m, just as \033[1mcat - >> file\033[0m would to a regular file.\n\n");
    printf("- \033[1mfsck fsname\033[0m : checks if the file system is valid: if the magic number is valid, if "
           "the hashes of all blocks are valid, if the inodes and blocks declared free or allocated in the bitmap "
           "are valid, if types of block are coherent, if the container size is coherent and if super bloc "
           "informations are coherent.\n\n");
    printf("- \033[1mmount fsname\033[0m : mount blocks locks tools for the container.\n\n");
    printf("- \033[1munmount fsname\033[0m : unmount blocks locks tools for the container.\n\n");
    printf(
        "- \033[1mfind fsname\033[0m [\033[1m-name\033[0m] [\033[1m-atime\033[0m] [\033[1m-ctime\033[0m] "
        "[\033[1m-mtime\033[0m] [\033[1m-size\033[0m] : Display the names of all files who match any of the following "
        "mask used\n\n"
        "  \033[1mfind fsname -name nom\033[0m : display files whose name contains the given argument\n"
        "  \033[1mfind fsname -atime MM dd hh:mm\033[0m : display files whose last access time correspond to the given "
        "argument\n"
        "  \033[1mfind fsname -ctime MM dd hh:mm\033[0m : display files whose creation time correspond to the given "
        "argument\n"
        "  \033[1mfind fsname -mtime MM dd hh:mm\033[0m : display files whose last modification time correspond to the "
        "given "
        "argument\n"
        "  \033[1mfind fsname -size [+/-]size\033[0m : display files whose size correspond to the given argument "
        "(+wanted_size / "
        "-wanted_size)\n");
}

int help_cmd(const struct command *command) {
    if (command->command_type != Help) {
        perror("Help run the wrong command");
        return EXIT_FAILURE;
    }
    print_help();
    return EXIT_SUCCESS;
}
