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

    if (c->nb_args < 1) {
        fprintf(stderr, "Wrong number of argument for find : %ld should be 1.\n", c->nb_args);
        return EXIT_FAILURE;
    }

    /**
     * Options à faire :
     * -name : nom
     * -atime : access_time
     * -ctime : creation_time
     * -mtime : modification_time
     * -size +x : taille supérieur à x
     * -size -x : taille infèrieur à x
     * -size x : taille égale à x
     */

    int name_start = -1;
    int name_end = -1;
    int creation_time_start = -1;
    int creation_time_end = -1;
    int access_time_start = -1;
    int access_time_end = -1;
    int modification_time_start = -1;
    int modification_time_end = -1;
    int supSize_start = -1;
    int supSize_end = -1;
    int infSize_start = -1;
    int infSize_end = -1;
    int eqSize_start = -1;
    int eqSize_end = -1;

    bool flags = false;

    char **list = malloc(c->nb_args * sizeof(char *));
    if (list == NULL) {
        perror("Error malloc");
        return EXIT_FAILURE;
    }

    int size = 0;
    for (int i = 0; i < c->nb_args; i++) {
        if (strcmp(c->args[i], "-name") == 0) {
            flags = true;
            if (name_start == -1) {
                name_start = size;
                name_end = size;
            } else
                name_end++;
        } else if (strcmp(c->args[i], "-ctime") == 0) {
            flags = true;
            if (creation_time_start == -1) {
                creation_time_start = size;
                creation_time_end = size;
            } else
                creation_time_end++;
        } else if (strcmp(c->args[i], "-atime") == 0) {
            flags = true;
            if (access_time_start == -1) {
                access_time_start = size;
                access_time_end = size;
            } else
                access_time_end++;
        } else if (strcmp(c->args[i], "-mtime") == 0) {
            flags = true;
            if (modification_time_start == -1) {
                modification_time_start = size;
                modification_time_end = size;
            } else
                modification_time_end++;
        } else if (strcmp(c->args[i], "-size") == 0) {
            flags = true;
            if ((c->args[i + 1])[0] == '+') {
                if (supSize_start == -1) {
                    supSize_start = size;
                    supSize_end = size;
                } else
                    supSize_end++;
            } else if ((c->args[i + 1])[0] == '-') {
                if (infSize_start == -1) {
                    infSize_start = size;
                    infSize_end = size;
                } else
                    infSize_end++;
            } else if (eqSize_start == -1) {
                eqSize_end = size;
                eqSize_start = size;
            } else
                eqSize_end++;
        } else {
            list[size++] = c->args[i];
        }
    }

    int fd = open_container_to_read_write(c->container_path);
    if (fd < 0)
        return EXIT_FAILURE;

    if (name_start > -1)
        print_inodes_by_name(fd, flags, name_start, name_end, list);
    if (creation_time_start > -1)
        print_inodes_by_date(fd, true, false, false, creation_time_start, creation_time_end, list);
    if (access_time_start > -1)
        print_inodes_by_date(fd, false, true, false, access_time_start, access_time_end, list);
    if (modification_time_start > -1)
        print_inodes_by_date(fd, false, false, true, modification_time_start, modification_time_end, list);
    if (supSize_start > -1)
        print_inodes_by_size(fd, true, false, supSize_start, supSize_end, list);
    if (infSize_start > -1)
        print_inodes_by_size(fd, false, true, infSize_start, infSize_end, list);
    if (eqSize_start > -1)
        print_inodes_by_size(fd, false, false, eqSize_start, eqSize_end, list);

    free(list);
    close(fd);
    return EXIT_SUCCESS;
}