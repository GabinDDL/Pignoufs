#include "ls.h"

#include "../container/container_inode_management.h"
#include "../container/container_utils.h"
#include "../structures/inode_block.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/**
 * Compare le noù de deux inodes afin de faciliter le tri
 */
static int compare_str(const void *a, const void *b) {
    const struct inode_block_with_address *i = *(const struct inode_block_with_address **)a;
    const struct inode_block_with_address *j = *(const struct inode_block_with_address **)b;

    return strcmp(i->inode->data.name, j->inode->data.name);
}

/**
 * Affiche les informations demandés d'une inode
 */
static int print_inode(const struct inode_block_with_address *i, bool option_l) {
    if (i == NULL || i->inode == NULL)
        return EXIT_FAILURE;

    struct inode_block *ib = i->inode;

    if (!option_l) {
        printf("%s\n", (&ib->data)->name);
        return EXIT_SUCCESS;
    }

    char perms[10] = "-------";

    if (get_rights_read(ib))
        perms[1] = 'x';
    if (get_rights_write(ib))
        perms[2] = 'w';
    if (get_lock_read(ib))
        perms[4] = 'x';
    if (get_lock_write(ib))
        perms[5] = 'w';

    time_t t_mod = (time_t)(&ib->data)->last_modification_date;
    time_t t_crt = (time_t)(&ib->data)->creation_date;
    time_t t_acc = (time_t)(&ib->data)->last_access_date;
    struct tm tm, tc, ta;
    char buf_mod[20], buf_cr[20], buf_ac[20];

    localtime_r(&t_mod, &tm);
    strftime(buf_mod, sizeof buf_mod, "%b %d %H:%M", &tm);

    localtime_r(&t_crt, &tc);
    strftime(buf_cr, sizeof buf_cr, "%b %d %H:%M", &tc);

    localtime_r(&t_acc, &ta);
    strftime(buf_ac, sizeof buf_ac, "%b %d %H:%M", &ta);

    printf("%s / %8uo / %s / %s / %s / %s\n", perms, (&ib->data)->size, buf_cr, buf_ac, buf_mod, (ib->data.name));

    return EXIT_SUCCESS;
}

int ls_cmd(const struct command *c) {
    if (c->command_type != Ls) {
        perror("Ls run the wrong command");
        return EXIT_FAILURE;
    }

    int fd = open_container_to_read_write(c->container_path);
    if (fd < 0) {
        return EXIT_FAILURE;
    }

    bool option_l = false;
    bool option_t = false;

    char **list = malloc((c->nb_args) * sizeof(char *));
    int size = 0;
    for (size_t i = 0; i < c->nb_args; i++) {
        if (strcmp(c->args[i], "-l") == 0)
            option_l = true;
        else if (strcmp(c->args[i], "-t") == 0)
            option_t = true;
        else if (is_system_name_file(c->args[i]))
            list[size++] = strdup(c->args[i]);
        else
            fprintf(stderr, "Wrong argument for ls : File named %s isn't correct !.\n", c->args[i]);
    }

    int32_t nb_bitmaps = 0;
    struct inode_block_with_address **inodes = NULL;
    int nb_inodes = list_inodes(fd, &inodes, &nb_bitmaps, list, size);

    if (nb_inodes == -1) {
        for (int i = 0; i < size; i++)
            free(list[i]);
        free(list);
        close(fd);
        return EXIT_FAILURE;
    }

    if (option_t) {
        qsort(inodes, nb_inodes, sizeof(*inodes), compare_str);
    }

    for (int j = 0; j < nb_inodes; j++) {
        print_inode(inodes[j], option_l);
    }

    for (size_t i = 0; i < nb_inodes; i++)
        cleanup_inode_block_with_address(fd, inodes[i]);

    for (int k = 0; k < size; k++)
        free(list[k]);

    free(list);
    free(inodes);
    close(fd);
    return EXIT_SUCCESS;
}
