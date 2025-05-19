#include "command.h"

#include <stdio.h>
#include <string.h>

struct command *init_command(COMMAND_TYPE ctype, const char *container_path, size_t nb_args, const char *args[]) {
    if (nb_args > MAX_ARGUMENT_SIZE) { // Check du nombre d'arguments
        perror("Cannot initialize a number of args upper than the max");
        return NULL;
    }
    struct command *command = malloc(sizeof(struct command));
    if (command == NULL) {
        perror("Cannot malloc command");
        return NULL;
    }
    command->command_type = ctype;
    if (ctype == Help || ctype == Unknown) { // Si commande de ce type, pas besoin d'initialiser des arguments
        command->args = NULL;
        command->container_path = NULL;
        command->nb_args = 0;
        return command;
    }
    if (container_path == NULL) { // Le chemin du conteneur doit être non null
        perror("Cannot initialize null container path for non help command");
        free(command);
        return NULL;
    }
    command->container_path = malloc((strlen(container_path) + 1) * sizeof(char));
    if (command->container_path == NULL) {
        perror("Cannot malloc command container path");
        free(command);
        return NULL;
    }
    strcpy(command->container_path, container_path); // Copie du chemin du conteneur
    command->nb_args = nb_args;
    if (command->nb_args == 0 || args == NULL) { // N'initialise pas les arguments si il n'y en a pas
        command->args = NULL;
        return command;
    }

    command->args = malloc(nb_args * sizeof(char *));
    if (command->args == NULL) {
        perror("Cannot malloc command args");
        free(command->container_path);
        free(command);
    }
    for (size_t i = 0; i < nb_args; i++) { // Initialise tout les arguments
        command->args[i] = malloc((strlen(args[i]) + 1) * sizeof(char));
        if (command->args[i] == NULL) {
            fprintf(stderr, "Cannot malloc command arg %ld\n", i);
            for (size_t j = 0; j < i; j++) {
                free(command->args[j]);
            }
            free(command->args);
            free(command->container_path);
            free(command);
            return NULL;
        }
        strcpy(command->args[i], args[i]); // Copie de l'argument i
    }
    return command;
}

void free_command(struct command *command) {
    if (command == NULL) {
        return;
    }
    for (size_t i = 0; i < command->nb_args; i++) {
        if (command->args[i] != NULL) {
            free(command->args[i]);
        }
    }
    if (command->args != NULL) {
        free(command->args);
    }
    if (command->container_path != NULL) {
        free(command->container_path);
    }
    free(command);
}
