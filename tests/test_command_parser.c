#include "../src/run/command_parser.h"
#include "test.h"

#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#define NB_CASES 8

void test_parse_command_without_command(test_info *);
void test_parse_command_without_container(test_info *);
void test_parse_command_help_without_container(test_info *);
void test_parse_command_with_only_container(test_info *);
void test_parse_command_with_unknown_command(test_info *);
void test_parse_command_with_few_args(test_info *);
void test_parse_command_with_max_args(test_info *);
void test_parse_command_with_upper_than_max_args(test_info *);

test_info *test_command_parser() {
    test_case cases[NB_CASES] = {
        QUICK_CASE("Parse command without command", test_parse_command_without_command),
        QUICK_CASE("Parse command without container", test_parse_command_without_container),
        QUICK_CASE("Parse command help without container", test_parse_command_help_without_container),
        QUICK_CASE("Parse command with only container", test_parse_command_with_only_container),
        QUICK_CASE("Parse command with unknown command", test_parse_command_with_unknown_command),
        QUICK_CASE("Parse command with few args", test_parse_command_with_few_args),
        QUICK_CASE("Parse command with max args", test_parse_command_with_max_args),
        QUICK_CASE("Parse command with upper than max args", test_parse_command_with_upper_than_max_args)};

    int saved_stderr = dup(STDERR_FILENO);
    int null_fd = open("/dev/null", O_WRONLY);

    dup2(null_fd, STDERR_FILENO);
    close(null_fd);

    test_info *info = cinta_run_cases("Command parser tests", cases, NB_CASES);

    dup2(saved_stderr, STDERR_FILENO);
    close(saved_stderr);
    return info;
}

void test_parse_command_without_command(test_info *info) {
    const char *args[2] = {"pignoufs"};
    struct command *command = parse_command(1, args);
    CINTA_ASSERT_NULL(command, info);
}

void test_parse_command_without_container(test_info *info) {
    const char *args[2] = {"pignoufs", "mkfs"};
    struct command *command = parse_command(2, args);
    CINTA_ASSERT_NULL(command, info);
}

void test_parse_command_help_without_container(test_info *info) {
    const char *args[2] = {"pignoufs", "help"};
    struct command *command = parse_command(2, args);
    CINTA_ASSERT_NOT_NULL(command, info);
    CINTA_ASSERT_INT(command->command_type, Help, info);
    CINTA_ASSERT_INT(command->nb_args, 0, info);
    CINTA_ASSERT_NULL(command->args, info);
    CINTA_ASSERT_NULL(command->container_path, info);
    free_command(command);
}

void test_parse_command_with_only_container(test_info *info) {
    const char *args[3] = {"pignoufs", "mkfs", "test_fsname"};
    struct command *command = parse_command(3, args);
    CINTA_ASSERT_NOT_NULL(command, info);
    CINTA_ASSERT_INT(command->command_type, Mkfs, info);
    CINTA_ASSERT_INT(command->nb_args, 0, info);
    CINTA_ASSERT_NULL(command->args, info);
    CINTA_ASSERT_NOT_NULL(command->container_path, info);
    CINTA_ASSERT_STRING(command->container_path, args[2], info)
    free_command(command);
}

void test_parse_command_with_unknown_command(test_info *info) {
    const char *args[4] = {"pignoufs", "test_command", "test_fsname", "arg"};
    struct command *command = parse_command(3, args);
    CINTA_ASSERT_NOT_NULL(command, info);
    CINTA_ASSERT_INT(command->command_type, Unknown, info);
    CINTA_ASSERT_INT(command->nb_args, 0, info);
    CINTA_ASSERT_NULL(command->args, info);
    CINTA_ASSERT_NULL(command->container_path, info);
    free_command(command);
}

void test_parse_command_with_few_args(test_info *info) {
    const char *args[6] = {"pignoufs", "cp", "fsname", "arg1", "arg2", "arg3"};
    struct command *command = parse_command(6, args);
    CINTA_ASSERT_NOT_NULL(command, info);
    CINTA_ASSERT_INT(command->command_type, Cp, info);
    CINTA_ASSERT_INT(command->nb_args, 3, info);
    CINTA_ASSERT_NOT_NULL(command->args, info);
    CINTA_ASSERT_NOT_NULL(command->container_path, info);
    CINTA_ASSERT_STRING(command->container_path, args[2], info);
    for (size_t i = 0; i < 3; i++) {
        CINTA_ASSERT_STRING(command->args[i], args[3 + i], info);
    }

    free_command(command);
}
void test_parse_command_with_max_args(test_info *info) {
    char **args_malloc = malloc(sizeof(char *) * (MAX_ARGUMENT_SIZE + 3));

    for (int i = 0; i < MAX_ARGUMENT_SIZE + 3; i++) {
        args_malloc[i] = malloc((16 * sizeof(char)));
        if (args_malloc[i] == NULL) {
            perror("malloc");
            exit(1);
        }
        if (i == 0) {
            sprintf(args_malloc[i], "pignoufs");
        } else if (i == 1) {
            sprintf(args_malloc[i], "lock");
        } else if (i == 2) {
            sprintf(args_malloc[i], "test_container");
        } else {
            sprintf(args_malloc[i], "arg%d", i - 3);
        }
    }
    const char **args = (const char **)args_malloc;
    struct command *command = parse_command(MAX_ARGUMENT_SIZE + 3, args);
    CINTA_ASSERT_NOT_NULL(command, info);
    CINTA_ASSERT_INT(command->command_type, Lock, info);
    CINTA_ASSERT_INT(command->nb_args, MAX_ARGUMENT_SIZE, info);
    CINTA_ASSERT_NOT_NULL(command->args, info);
    CINTA_ASSERT_NOT_NULL(command->container_path, info);
    CINTA_ASSERT_STRING(command->container_path, args_malloc[2], info);

    for (size_t i = 0; i < MAX_ARGUMENT_SIZE; i++) {
        CINTA_ASSERT_STRING(command->args[i], args_malloc[i + 3], info);
        free(args_malloc[i + 3]);
    }
    for (size_t i = 0; i < 3; i++) {
        free(args_malloc[i]);
    }
    free(args_malloc);
    free_command(command);
}
void test_parse_command_with_upper_than_max_args(test_info *info) {
    char **args_malloc = malloc(sizeof(char *) * (MAX_ARGUMENT_SIZE + 4));
    for (int i = 0; i < MAX_ARGUMENT_SIZE + 4; i++) {
        args_malloc[i] = malloc((16 * sizeof(char)));
        if (args_malloc[i] == NULL) {
            perror("malloc");
            exit(1);
        }
        if (i == 0) {
            sprintf(args_malloc[i], "pignoufs");
        } else if (i == 1) {
            sprintf(args_malloc[i], "lock");
        } else if (i == 2) {
            sprintf(args_malloc[i], "test_container");
        } else {
            sprintf(args_malloc[i], "arg%d", i - 3);
        }
    }
    const char **args = (const char **)args_malloc;
    struct command *command = parse_command(MAX_ARGUMENT_SIZE + 4, args);
    CINTA_ASSERT_NULL(command, info);
    for (size_t i = 0; i < MAX_ARGUMENT_SIZE + 4; i++) {
        free(args_malloc[i]);
    }
    free(args_malloc);
    free_command(command);
}
