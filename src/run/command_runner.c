#include "command_runner.h"

#include "../command/add.h"
#include "../command/addinput.h"
#include "../command/cat.h"
#include "../command/chmod.h"
#include "../command/command.h"
#include "../command/cp.h"
#include "../command/df.h"
#include "../command/find.h"
#include "../command/fsck.h"
#include "../command/help.h"
#include "../command/input.h"
#include "../command/lock.h"
#include "../command/ls.h"
#include "../command/mkfs.h"
#include "../command/mount.h"
#include "../command/rm.h"
#include "../command/unmount.h"

#include <stdio.h>

int run_command(const struct command *command) {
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
            return ls_cmd(command);
        case Df:
            return df_cmd(command);
        case Cp:
            return cp_cmd(command);
        case Rm:
            return rm_cmd(command);
        case Lock:
            return lock_cmd(command);
        case Chmod:
            return chmod_cmd(command);
        case Cat:
            return cat_cmd(command);
        case Input:
            return input_cmd(command);
        case Add:
            return add_cmd(command);
        case AddInput:
            return addinput_cmd(command);
        case Fsck:
            return fsck_cmd(command);
        case Mount:
            return mount_cmd(command);
        case Unmount:
            return unmount_cmd(command);
        case Find:
            return find_cmd(command);
        default:
            perror("Unknown command");
            return EXIT_FAILURE;
    }
}
