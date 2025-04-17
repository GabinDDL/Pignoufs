#ifndef COMMAND_H
#define COMMAND_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ARGUMENT_SIZE 256

typedef enum command_type {
    Help = 0,
    Mkfs = 1,
    Ls = 2,
    Df = 3,
    Cp = 4,
    Rm = 5,
    Lock = 6,
    Chmod = 7,
    Cat = 8,
    Input = 9,
    Add = 10,
    AddInput = 11,
    Fsck = 12,
    Mount = 13,
    Unmount = 14,
    Unknown = 15
} COMMAND_TYPE;

struct command {
    COMMAND_TYPE command_type;
    char *container_path;
    char **args;
    size_t nb_args;
};

/**
 * Initialise une commande en lui donnant son type, son chemin de conteneur, son nombre d'argument qui ne doit pas
 * dépasser le nombre max et ses arguments.
 */
struct command *init_command(COMMAND_TYPE ctype, char *container_path, size_t nb_args, char *args[]);

/**
 * Libère la mémoire de la structure de commande
 */
void free_command(struct command *command);

#endif // COMMAND_H
