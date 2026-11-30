#include "testing.h"

static int ascii_file_contains(const char *filename, const char *value) {
    int result = -1;
    char *contents = stasis_testing_read_ascii(filename);
    if (!contents) {
        SYSERROR("unable to read %s: %s", filename, strerror(errno));
        return result;
    }
    result = strcmp(contents, value) == 0;
    guard_free(contents);
    return result;
}

TEST_UNIT(shell_output_null_args) {
    char *result;
    int status;
    result = shell_output(NULL, &status);
    TEST_ASSERT(strcmp(result, "") == 0, "no output expected");
    TEST_ASSERT(status != 0, "expected a non-zero exit code due to null argument string");
    guard_free(result);
    TEST_RETURN
}

TEST_UNIT(shell_output_non_zero_exit) {
    char *result;
    int status;
    result = shell_output("HELLO1234 WORLD", &status);
    TEST_ASSERT(strcmp(result, "") == 0, "no output expected");
    TEST_ASSERT(status != 0, "expected a non-zero exit code due to intentional error");
    guard_free(result);
    TEST_RETURN
}

TEST_UNIT(shell_output) {
    char *result;
    int status;
    result = shell_output("echo HELLO WORLD", &status);
    TEST_ASSERT(strcmp(result, "HELLO WORLD\n") == 0, "output message was incorrect");
    TEST_ASSERT(status == 0, "expected zero exit code");
    guard_free(result);
    TEST_RETURN
}

TEST_UNIT(shell_safe) {
    struct Process proc;
    memset(&proc, 0, sizeof(proc));
    shell_safe(&proc, "true");
    TEST_ASSERT(proc.returncode == 0, "expected a zero exit code");
    TEST_RETURN
}

TEST_UNIT(shell_safe_verify_restrictions) {
    struct Process proc;

    const char *invalid_chars = STASIS_SHELL_SAFE_RESTRICT;
    for (size_t i = 0; i < strlen(invalid_chars); i++) {
        char cmd[PATH_MAX] = {0};
        memset(&proc, 0, sizeof(proc));

        snprintf(cmd, sizeof(cmd), "true%c false", invalid_chars[i]);
        shell_safe(&proc, cmd);
        TEST_ASSERT(proc.returncode == -1, "expected a negative result due to intentional error");
    }
    TEST_RETURN
}

TEST_UNIT(shell_null_proc) {
    int returncode = shell(NULL, "true");
    TEST_ASSERT(returncode == 0, "expected a zero exit code");
    TEST_RETURN
}

TEST_UNIT(shell_null_args) {
    struct Process proc;
    memset(&proc, 0, sizeof(proc));
    shell(&proc, NULL);
    TEST_ASSERT(proc.returncode < 0, "expected a non-zero/negative exit code");
    TEST_RETURN
}

TEST_UNIT(shell_exit) {
    struct Process proc;
    memset(&proc, 0, sizeof(proc));
    shell(&proc, "true");
    TEST_ASSERT(proc.returncode == 0, "expected a zero exit code");
    TEST_RETURN
}

TEST_UNIT(shell_non_zero_exit) {
    struct Process proc;
    memset(&proc, 0, sizeof(proc));
    shell(&proc, "false");
    TEST_ASSERT(proc.returncode != 0, "expected a non-zero exit code");
    TEST_RETURN
}

TEST_UNIT(shell) {
    struct Process procs[] = {
            {.f_stdout = "", .f_stderr = "", .redirect_stderr = 0, .returncode = 0},
            {.f_stdout = "stdout.log", .f_stderr = "", .redirect_stderr = 0, .returncode = 0},
            {.f_stdout = "", .f_stderr = "stderr.log", .redirect_stderr = 0, .returncode = 0},
            {.f_stdout = "stdouterr.log", .f_stderr = "", .redirect_stderr = 1, .returncode = 0},
    };
    for (size_t i = 0; i < sizeof(procs) / sizeof(*procs); i++) {
        shell(&procs[i], "echo test_stdout; echo test_stderr >&2");
        struct Process *proc = &procs[i];
        switch (i) {
            case 0:
                TEST_ASSERT(proc->returncode == 0, "echo should not fail");
                break;
            case 1:
                TEST_ASSERT(proc->returncode == 0, "echo should not fail");
                TEST_ASSERT(access(proc->f_stdout, F_OK) == 0, "stdout.log should exist");
                TEST_ASSERT(access(proc->f_stderr, F_OK) != 0, "stderr.log should not exist");
                TEST_ASSERT(ascii_file_contains(proc->f_stdout, "test_stdout\n"), "output file did not contain test message");
                remove(proc->f_stdout);
                break;
            case 2:
                TEST_ASSERT(proc->returncode == 0, "echo should not fail");
                TEST_ASSERT(access(proc->f_stdout, F_OK) != 0, "stdout.log should not exist");
                TEST_ASSERT(access(proc->f_stderr, F_OK) == 0, "stderr.log should exist");
                TEST_ASSERT(ascii_file_contains(proc->f_stderr, "test_stderr\n"), "output file did not contain test message");
                remove(proc->f_stderr);
                break;
            case 3:
                TEST_ASSERT(proc->returncode == 0, "echo should not fail");
                TEST_ASSERT(access("stdouterr.log", F_OK) == 0, "stdouterr.log should exist");
                TEST_ASSERT(access("stderr.log", F_OK) != 0, "stdout.log should not exist");
                TEST_ASSERT(access("stderr.log", F_OK) != 0, "stderr.log should not exist");
                TEST_ASSERT(ascii_file_contains(proc->f_stdout, "test_stdout\ntest_stderr\n"), "output file did not contain test message");
                remove(proc->f_stdout);
                remove(proc->f_stderr);
                break;
            default:
                break;
        }
    }
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(shell_output_null_args),
        TEST_UNIT_REPR(shell_output_non_zero_exit),
        TEST_UNIT_REPR(shell_output),
        TEST_UNIT_REPR(shell_safe_verify_restrictions),
        TEST_UNIT_REPR(shell_safe),
        TEST_UNIT_REPR(shell_null_proc),
        TEST_UNIT_REPR(shell_null_args),
        TEST_UNIT_REPR(shell_non_zero_exit),
        TEST_UNIT_REPR(shell_exit),
        TEST_UNIT_REPR(shell),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}
