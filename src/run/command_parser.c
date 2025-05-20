#include "command_parser.h"

#include "../utils/int_utils.h"

#include <stdio.h>
#include <string.h>

/**
 * Donne le commande associée au nom de commande
 */
static COMMAND_TYPE get_command_type(const char *command_name) {
    if (strcmp(command_name, "help") == 0) {
        return Help;
    }
    if (strcmp(command_name, "mkfs") == 0) {
        return Mkfs;
    }
    if (strcmp(command_name, "ls") == 0) {
        return Ls;
    }
    if (strcmp(command_name, "df") == 0) {
        return Df;
    }
    if (strcmp(command_name, "cp") == 0) {
        return Cp;
    }
    if (strcmp(command_name, "rm") == 0) {
        return Rm;
    }
    if (strcmp(command_name, "lock") == 0) {
        return Lock;
    }
    if (strcmp(command_name, "chmod") == 0) {
        return Chmod;
    }
    if (strcmp(command_name, "cat") == 0) {
        return Cat;
    }
    if (strcmp(command_name, "input") == 0) {
        return Input;
    }
    if (strcmp(command_name, "add") == 0) {
        return Add;
    }
    if (strcmp(command_name, "addinput") == 0) {
        return AddInput;
    }
    if (strcmp(command_name, "fsck") == 0) {
        return Fsck;
    }
    if (strcmp(command_name, "mount") == 0) {
        return Mount;
    }
    if (strcmp(command_name, "unmount") == 0) {
        return Unmount;
    }
    if (strcmp(command_name, "find") == 0) {
        return Find;
    }
    return Unknown;
}

struct command *parse_command(int argc, const char *argv[]) {
    if (argc <= 1) {
        perror("A command is needed to parse");
        return NULL;
    }
    COMMAND_TYPE ctype = get_command_type(argv[1]); // Parse le nombre commande

    const char *container_path;
    if (argc == 2) { // Si il n'y a pas de conteneur donné
        container_path = NULL;
    } else {
        container_path = argv[2];
    }

    const char **args;
    if (argc == 3) { // Si il n'y a pas d'argument donné
        args = NULL;
    } else {
        args = argv + 3;
    }
    return init_command(ctype, container_path, MAX(0, argc - 3), args); // Retourne la structure de commande
}
