#include "ls.h"

int ls_cmd(struct command *c) {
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
        qsort(list, size, sizeof(*list), compare_str);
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

int compare_str(const void *a, const void *b) {
    const struct inode_block_with_address *i = *(const struct inode_block_with_address **)a;
    const struct inode_block_with_address *j = *(const struct inode_block_with_address **)b;

    return strcmp(i->inode->data.name, j->inode->data.name);
}

int print_inode(struct inode_block_with_address *i, bool option_l) {
    if (i == NULL || i->inode == NULL)
        return EXIT_FAILURE;

    struct inode_block *ib = i->inode;

    if (!option_l) {
        printf("%s\n", (&ib->data)->name);
        return EXIT_SUCCESS;
    }

    uint32_t flags = (&ib->data)->flags;
    char perms[10] = "---------";

    if (flags & 0x1)
        perms[0] = 'r';
    if (flags & 0x2)
        perms[1] = 'w';
    if (flags & 0x4)
        perms[2] = 'x';
    if (flags & 0x8)
        perms[3] = 'r';
    if (flags & 0x10)
        perms[4] = 'w';
    if (flags & 0x20)
        perms[5] = 'x';
    if (flags & 0x40)
        perms[6] = 'r';
    if (flags & 0x80)
        perms[7] = 'w';
    if (flags & 0x100)
        perms[8] = 'x';

    time_t t_mod = (time_t)(&ib->data)->last_modification_date;
    struct tm tm;
    char buf_mod[20];

    localtime_r(&t_mod, &tm);
    strftime(buf_mod, sizeof buf_mod, "%b %d %H:%M", &tm);

    printf("%s %8u %s %s\n", perms, (&ib->data)->size, buf_mod, (&ib->data)->name);

    return EXIT_SUCCESS;
}
