#include "find.h"
#include "../container/container_inode_management.h"
#include "../container/container_utils.h"
#include "../structures/inode_block.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

int find_cmd(const struct command *c) {
    if (c->command_type != Find) {
        perror("Find run the wrong command");
        return EXIT_FAILURE;
    }

    if (c->nb_args < 2) {
        fprintf(stderr, "Wrong number of argument for find : %ld but should be at least 2.\n", c->nb_args);
        return EXIT_FAILURE;
    }

    if (c->nb_args % 2 == 1) {
        fprintf(stderr, "Wrong number of argument for find : %ld should be even.\n", c->nb_args);
        return EXIT_FAILURE;
    }

    int name = -1;
    int creation_time = -1;
    int access_time = -1;
    int modification_time = -1;
    int supSize = -1;
    int infSize = -1;
    int eqSize = -1;

    bool flags = false;

    char **list = malloc(c->nb_args * sizeof(char *));
    if (list == NULL) {
        perror("Error malloc");
        return EXIT_FAILURE;
    }

    int size = 0;
    for (int i = 0; i < c->nb_args; i += 2) {
        if (strcmp(c->args[i], "-name") == 0) {
            flags = true;
            if (name == -1) {
                name = size;
                list[size++] = c->args[i + 1];
            } else {
                fprintf(stderr, "Flag -name already used !");
                return EXIT_FAILURE;
            }
        } else if (strcmp(c->args[i], "-ctime") == 0) {
            flags = true;
            if (creation_time == -1) {
                creation_time = size;

                char* month = c->args[i + 1];
                char* day = c->args[i + 2];
                char* hour = c->args[i + 3];

                char *arg = malloc(32);
                snprintf(arg, 32, "%s %s %s", month, day, hour);
                list[size++] = arg;
                i+=2;
            } else {
                fprintf(stderr, "Flag -ctime already used !");
                return EXIT_FAILURE;
            }
        } else if (strcmp(c->args[i], "-atime") == 0) {
            flags = true;
            if (access_time == -1) {
                access_time = size;
                
                char* month = c->args[i + 1];
                char* day = c->args[i + 2];
                char* hour = c->args[i + 3];

                char *arg = malloc(32);
                snprintf(arg, 32, "%s %s %s", month, day, hour);
                list[size++] = arg;
                i+=2;
            } else {
                fprintf(stderr, "Flag -atime already used !");
                return EXIT_FAILURE;
            }
        } else if (strcmp(c->args[i], "-mtime") == 0) {
            flags = true;
            if (modification_time == -1) {
                modification_time = size;
                
                char* month = c->args[i + 1];
                char* day = c->args[i + 2];
                char* hour = c->args[i + 3];

                char *arg = malloc(32);
                snprintf(arg, 32, "%s %s %s", month, day, hour);
                list[size++] = arg;
                i=+2;
            } else {
                fprintf(stderr, "Flag -mtime already used !");
                return EXIT_FAILURE;
            }
        } else if (strcmp(c->args[i], "-size") == 0) {
            flags = true;
            if ((c->args[i + 1])[0] == '+') {
                if (supSize == -1) {
                    supSize = size;
                    list[size++] = c->args[i + 1];
                } else {
                    fprintf(stderr, "Flag -size already used !");
                    return EXIT_FAILURE;
                }
            } else if ((c->args[i + 1])[0] == '-') {
                if (infSize == -1) {
                    infSize = size;
                    list[size++] = c->args[i + 1];
                } else {
                    fprintf(stderr, "Flag -name already used !");
                    return EXIT_FAILURE;
                }
            } else if (eqSize == -1) {
                eqSize = size;
                list[size++] = c->args[i + 1];
            } else {
                fprintf(stderr, "Flag -size already used !");
                return EXIT_FAILURE;
            }
        } else {
            fprintf(stderr, "Wrong argument : %s isn't a correct argument", c->args[i]);
            return EXIT_FAILURE;
        }
    }

    if (!flags) {
        perror("Error : No flags used with find !");
        return EXIT_FAILURE;
    }

    int fd = open_container_to_read_write(c->container_path);
    if (fd < 0)
        return EXIT_FAILURE;

    if (name > -1)
        print_inodes_by_name(fd, list[name]);
    if (creation_time > -1)
        print_inodes_by_date(fd, true, false, false, list[creation_time]);
    if (access_time > -1)
        print_inodes_by_date(fd, false, true, false, list[access_time]);
    if (modification_time > -1)
        print_inodes_by_date(fd, false, false, true, list[modification_time]);
    if (supSize > -1)
        print_inodes_by_size(fd, true, false, list[supSize]);
    if (infSize > -1)
        print_inodes_by_size(fd, false, true, list[infSize]);
    if (eqSize > -1)
        print_inodes_by_size(fd, false, false, list[eqSize]);

    free(list);
    close(fd);
    return EXIT_SUCCESS;
}