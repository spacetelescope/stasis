#include "testing.h"

const char *TEST_DATA_DIR;
extern char *dirstack[];
extern const ssize_t dirstack_max;
extern ssize_t dirstack_len;

TEST_UNIT(listdir) {
    const char *dirs[] = {
            "test_listdir",
            "test_listdir/1",
            "test_listdir/2",
            "test_listdir/3",
    };
    for (size_t i = 0; i < sizeof(dirs) / sizeof(*dirs); i++) {
        mkdir(dirs[i], 0755);
    }
    struct StrList *listing;
    listing = listdir(dirs[0]);
    TEST_ASSERT(listing != NULL, "listdir failed");
    TEST_ASSERT(listing && (strlist_count(listing) == (sizeof(dirs) / sizeof(*dirs)) - 1), "should have 3");
    guard_strlist_free(&listing);
    TEST_RETURN
}

TEST_UNIT(redact_sensitive) {
    const char *data[] = {
            "100 dollars!",
            "bananas apples pears",
            "have a safe trip",
    };
    const char *to_redact[] = {
            "dollars",
            "bananas",
            "have a safe trip",
            NULL,
    };
    const char *expected[] = {
            "100 ***REDACTED***!",
            "***REDACTED*** apples pears",
            "***REDACTED***",
    };

    for (size_t i = 0; i < sizeof(data) / sizeof(*data); i++) {
        char *input = strdup(data[i]);
        char output[100] = {0};
        redact_sensitive(to_redact, sizeof(to_redact) / sizeof(*to_redact), input, output, sizeof(output) - 1);
        TEST_ASSERT(strcmp(output, expected[i]) == 0, "incorrect redaction");
        guard_free(input);
    }
    TEST_RETURN
}

TEST_UNIT(fix_tox_conf) {
    const char *filename = "tox.ini";
    const char *data = "[testenv]\n"
                       "key_before = 1\n"
                       "commands = pytest -sx tests\n"
                       "key_after = 2\n";
    const char *expected = "{posargs}\n";
    char *result = NULL;
    struct tpl_pool *tpl = tpl_init();
    FILE *fp;

    remove(filename);
    fp = fopen(filename, "w");
    if (fp) {
        fprintf(fp, "%s", data);
        fclose(fp);
        TEST_ASSERT(fix_tox_conf(filename, &result, PATH_MAX, &tpl) == 0, "fix_tox_conf failed");
    } else {
        TEST_ASSERT(false, "writing mock tox.ini failed");
    }

    char **lines = file_readlines(result, 0, 0, NULL);
    if (!lines) {
        TEST_THROW_ERROR("lines array should not be NULL");
    }
    if (!result) {
        TEST_THROW_ERROR("result should not be NULL");
    }
    TEST_ASSERT(strstr_array(lines, expected) != NULL, "{posargs} not found in result");
    guard_array_free(lines);

    remove(result);
    guard_free(result);
    tpl_free(&tpl);
    TEST_RETURN
}

TEST_UNIT(xml_pretty_print_in_place) {
    FILE *fp;
    const char *filename = "ugly.xml";
    const char *data = "<things><abc>123</abc><abc>321</abc></things>";
    const char *expected = "<?xml version=\"1.0\"?>\n"
                           "<things>\n"
                           "  <abc>123</abc>\n"
                           "  <abc>321</abc>\n"
                           "</things>\n";

    remove(filename);
    fp = fopen(filename, "w");
    if (fp) {
        fprintf(fp, "%s", data);
        fclose(fp);
        TEST_ASSERT(xml_pretty_print_in_place(
                filename,
                STASIS_XML_PRETTY_PRINT_PROG,
                STASIS_XML_PRETTY_PRINT_ARGS) == 0,
                   "xml pretty print failed (xmllint not installed?)");
    } else {
        TEST_ASSERT(false, "failed to create input file");
    }

    fp = fopen(filename, "r");
    char buf[STASIS_BUFSIZ] = {0};
    if (fread(buf, sizeof(*buf), sizeof(buf) - 1, fp) < 1) {
        TEST_ASSERT(false, "failed to consume formatted xml file contents");
    }
    TEST_ASSERT(strcmp(expected, buf) == 0, "xml file was not reformatted");
    fclose(fp);
    TEST_RETURN
}

TEST_UNIT(path_store) {
    char *dest = NULL;
    int result = path_store(&dest, PATH_MAX, ".", "test_path_store");
    TEST_ASSERT(result == 0, "path_store encountered an error");
    TEST_ASSERT(dest != NULL, "dest should not be NULL");
    TEST_ASSERT(dest && (access(dest, F_OK) == 0), "destination path was not created");
    rmtree(dest);
    guard_free(dest);
    TEST_RETURN
}

TEST_UNIT(isempty_dir) {
    const char *dname = "test_isempty_dir";
    rmtree(dname);
    mkdir(dname, 0755);
    TEST_ASSERT(isempty_dir(dname) > 0, "empty directory went undetected");

    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/file.txt", dname);
    touch(path);

    TEST_ASSERT(isempty_dir(dname) == 0, "populated directory went undetected");
    TEST_RETURN
}

TEST_UNIT(xmkstemp) {
    FILE *tempfp = NULL;
    char *tempfile;
    const char *data = "Hello, world!\n";

    tempfile = xmkstemp(&tempfp, "w");
    TEST_ASSERT(tempfile != NULL, "failed to create temporary file");
    fprintf(tempfp, "%s", data);
    fclose(tempfp);

    char buf[100] = {0};
    tempfp = fopen(tempfile, "r");
    const char *line = fgets(buf, sizeof(buf) - 1, tempfp);
    if (!line) {
        TEST_THROW_ERROR("file should contain data written earlier");
    }
    TEST_ASSERT(strcmp(line, buf) == 0, "file should contain the correct data");
    fclose(tempfp);

    TEST_ASSERT(strcmp(buf, data) == 0, "data written to temp file is incorrect");
    remove(tempfile);
    free(tempfile);
    TEST_RETURN
}

TEST_UNIT(msg) {
    int flags_indent[] = {
        0,
        STASIS_MSG_L1,
        STASIS_MSG_L2,
        STASIS_MSG_L3,
    };
    int flags_info[] = {
        //STASIS_MSG_NOP,
        STASIS_MSG_SUCCESS,
        STASIS_MSG_WARN,
        STASIS_MSG_ERROR,
        //STASIS_MSG_RESTRICT,
    };
    for (size_t i = 0; i < sizeof(flags_indent) / sizeof(*flags_indent); i++) {
        for (size_t x = 0; x < sizeof(flags_info) / sizeof(*flags_info); x++) {
            msg(flags_info[x] | flags_indent[i], "Indent level %zu...Message %zu\n", i, x);
        }
    }
    TEST_RETURN
}

TEST_UNIT(git_clone_and_describe) {
    struct Process proc;
    memset(&proc, 0, sizeof(proc));
    const char *repo = "localrepo";
    const char *repo_git = "localrepo.git";
    char *cwd = getcwd(NULL, PATH_MAX);

    // remove the bare repo, and local clone
    rmtree(repo);
    rmtree(repo_git);

    // initialize a bare repo so we can clone it
    char init_cmd[PATH_MAX];
    snprintf(init_cmd, sizeof(init_cmd), "git init --bare %s", repo_git);
    system(init_cmd);

    // clone the bare repo
    TEST_ASSERT(git_clone(&proc, repo_git, repo, NULL) == 0,
               "a local clone of bare repository should have succeeded");
    chdir(repo);

    // interact with it
    touch("README.md");
    system("git config user.name stasis");
    system("git config user.email null@null.null");
    system("git add README.md");
    system("git commit --no-gpg-sign -m Test");
    system("git push -u origin");
    system("git --no-pager log");

    // test git_describe is functional
    char *taginfo_none = git_describe(".");
    TEST_ASSERT(taginfo_none != NULL, "should be a git hash, not NULL");
    puts(taginfo_none);
    TEST_ASSERT(is_git_sha(taginfo_none) == true, "not a git hash");

    system("git tag -a 1.0.0 -m Mock");
    system("git push --tags origin");
    const char *taginfo = git_describe(".");
    puts(taginfo);
    TEST_ASSERT(taginfo != NULL, "should be 1.0.0, not NULL");
    TEST_ASSERT(startswith(taginfo, "1.0.0") == true, "just-created tag was not described correctly");
    chdir("..");

    char *taginfo_outer = git_describe(repo);
    puts(taginfo_outer);
    TEST_ASSERT(taginfo_outer != NULL, "should be 1.0.0, not NULL");
    TEST_ASSERT(startswith(taginfo_outer, "1.0.0") == true, "just-created tag was not described correctly (out-of-dir invocation)");

    char *taginfo_bad = git_describe("abc1234_not_here_or_there");
    TEST_ASSERT(taginfo_bad == NULL, "a repository that shouldn't exist... exists and has a tag.");
    chdir(cwd);
    guard_free(cwd);
    TEST_RETURN
}

TEST_UNIT(touch) {
    TEST_ASSERT(touch("touchedfile.txt") == 0, "touch failed");
    TEST_ASSERT(access("touchedfile.txt", F_OK) == 0, "touched file does not exist");
    remove("touchedfile.txt");
    TEST_RETURN
}

TEST_UNIT(find_program) {
    TEST_ASSERT(find_program("willnotexist123") == NULL, "did not return NULL");
    TEST_ASSERT(find_program("find") != NULL, "program not available (OS dependent)");
    TEST_RETURN
}

static int file_readlines_callback_modify(size_t size, char **line) {
    char *data = (*line);
    for (size_t i = 0; i < strlen(data); i++) {
        if (isalnum(data[i])) {
            data[i] = 'x';
        }
    }
    return 0;
}

static int file_readlines_callback_get_specific_line(size_t size, char **line) {
    char *data = (*line);
    for (size_t i = 0; i < strlen(data); i++) {
        if (!strcmp(data, "see?\n")) {
            return 0;
        }
    }
    return 1;
}


TEST_UNIT(file_readlines) {
    const char *filename = "file_readlines.txt";
    const char *data = "I am\na file\nwith multiple lines\nsee?\n";
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        TEST_THROW_ERROR("unable to open file: %s, %s", filename, strerror(errno));
    }
    if (fwrite(data, sizeof(*data), strlen(data), fp) != strlen(data)) {
        fclose(fp);
        TEST_THROW_ERROR("%s: short write", filename);
    }
    fclose(fp);

    char **result = NULL;
    result = file_readlines(filename, 0, 0, NULL);
    int i;
    for (i = 0; result[i] != NULL; i++);
    TEST_ASSERT(num_chars(data, '\n') == i, "incorrect number of lines in data");
    TEST_ASSERT(strcmp(result[3], "see?\n") == 0, "last line in data is incorrect'");
    guard_array_free(result);

    result = file_readlines(filename, 0, 0, file_readlines_callback_modify);
    TEST_ASSERT(strcmp(result[3], "xxx?\n") == 0, "last line should be: 'xxx?\\n'");
    guard_array_free(result);

    result = file_readlines(filename, 0, 0, file_readlines_callback_get_specific_line);
    TEST_ASSERT(strcmp(result[0], "see?\n") == 0, "the first record of the result is not the last line of the file 'see?\\n'");
    guard_array_free(result);
    remove(filename);
    TEST_RETURN
}

TEST_UNIT(path_dirname) {
    const char *data[] = {
            "a/b/c", "a/b",
            "This/is/a/test", "This/is/a",
    };
    for (size_t i = 0; i < sizeof(data) / sizeof(*data); i += 2) {
        const char *input = data[i];
        const char *expected = data[i + 1];
        char tmp[PATH_MAX] = {0};
        safe_strncpy(tmp, input, sizeof(tmp));

        char *result = path_dirname(tmp);
        TEST_ASSERT(strcmp(expected, result) == 0, "expected '%s', got '%s'", expected, result);
    }
    TEST_RETURN
}

TEST_UNIT(path_basename) {
    const char *data[] = {
        "a/b/c", "c",
        "This/is/a/test", "test",
    };
    for (size_t i = 0; i < sizeof(data) / sizeof(*data); i += 2) {
        const char *input = data[i];
        const char *expected = data[i + 1];
        char *result = path_basename(input);
        TEST_ASSERT(strcmp(expected, result) == 0, "expected %s, got %s", expected, result);
    }
    TEST_RETURN
}

TEST_UNIT(expandpath) {
    char *home = NULL;
    const char *homes[] = {
            "HOME",
            "USERPROFILE",
    };
    for (size_t i = 0; i < sizeof(homes) / sizeof(*homes); i++) {
        home = getenv(homes[i]);
        if (home) {
            break;
        }
    }
    if (!home) {
        TEST_THROW_ERROR("cannot expand without knowing the user's home directory path");
    }

    char path[PATH_MAX] = {0};
    safe_strncat(path, "~", sizeof(path));
    safe_strncat(path, DIR_SEP, sizeof(path));

    char *expanded = expandpath(path);
    TEST_ASSERT(startswith(expanded, home) > 0, "%s expected to start with %s", expanded, home);
    TEST_ASSERT(endswith(expanded, DIR_SEP) > 0, "the input string ends with a directory separator, the result did not");
    free(expanded);
    TEST_RETURN
}

TEST_UNIT(rmtree) {
    const char *root = "rmtree_dir";
    const char *tree[] = {
            "abc",
            "123",
            "cba",
            "321"
    };

    mkdir(root, 0755);
    for (size_t i = 0; i < sizeof(tree) / sizeof(*tree); i++) {
        char path[PATH_MAX];
        char mockfile[PATH_MAX + 10];
        snprintf(path, sizeof(path), "%s/%s", root, tree[i]);
        snprintf(mockfile, sizeof(mockfile), "%s/%zu.txt", path, i);
        if (mkdir(path, 0755)) {
            TEST_THROW_ERROR("mkdir failed: %s, %s", path, strerror(errno));
        }
        touch(mockfile);
    }
    TEST_ASSERT(rmtree(root) == 0, "rmtree should have been able to remove the directory");
    TEST_ASSERT(access(root, F_OK) < 0, "the directory is still present");
    TEST_RETURN
}

TEST_UNIT(dirstack) {
    const char *data[] = {
        "testdir",
        "1",
        "2",
        "3",
    };

    char cwd_start[PATH_MAX];
    getcwd(cwd_start, PATH_MAX);
    char cwd[PATH_MAX];
    getcwd(cwd, PATH_MAX);
    const size_t data_len = sizeof(data) / sizeof(*data);
    for (size_t i = 0; i < data_len; i++) {
        mkdir(data[i], 0755);
        pushd(data[i]);
        getcwd(cwd, PATH_MAX);
    }
    TEST_ASSERT(dirstack_len == (ssize_t) data_len, "expected %zu, got %zu", data_len, dirstack_len);
    TEST_ASSERT(strcmp(dirstack[0], cwd_start) == 0, "expected %s, got %s", cwd_start, dirstack[0]);

    for (int i = 1; i < dirstack_len; i++) {
        TEST_ASSERT(endswith(dirstack[i], data[i - 1]), "unexpected end %s on %s", data[i - 1], dirstack[i]);
    }

    for (size_t i = 0, x = dirstack_len - 1; x != 0 && i < data_len; i++, x--) {
        char *expected = strdup(dirstack[x]);
        popd();
        getcwd(cwd, PATH_MAX);
        TEST_ASSERT(strcmp(cwd, expected) == 0, "expected %s, got %s", expected, cwd);
        free(expected);
    }
    TEST_RETURN
}

TEST_UNIT(pushd_popd) {
    const char *dname = "testdir";
    rmtree(dname);
    char cwd_workspace[PATH_MAX];
    getcwd(cwd_workspace, PATH_MAX);

    TEST_ASSERT(mkdir(dname, 0755) == 0, "directory should not exist yet");
    TEST_ASSERT(pushd(dname) == 0, "failed to enter directory");
    char *cwd = getcwd(NULL, PATH_MAX);

    // we should be inside the test directory, not the starting directory
    TEST_ASSERT(strcmp(cwd_workspace, cwd) != 0, "");
    TEST_ASSERT(popd() == 0, "return from directory failed");
    guard_free(cwd);

    char *cwd_after_popd = getcwd(NULL, PATH_MAX);
    TEST_ASSERT(strcmp(cwd_workspace, cwd_after_popd) == 0, "should be the path where we started");
    guard_free(cwd_after_popd);
    TEST_RETURN
}

TEST_UNIT(pushd_popd_suggested_workflow) {
    const char *dname = "testdir";
    rmtree(dname);
    char cwd_workspace[PATH_MAX];
    getcwd(cwd_workspace, PATH_MAX);

    remove(dname);
    if (!mkdir(dname, 0755)) {
        if (!pushd(dname)) {
            char *cwd = getcwd(NULL, PATH_MAX);
            TEST_ASSERT(strcmp(cwd_workspace, cwd) != 0, "expected %s, got %s", cwd_workspace, cwd);
            // return from dir
            popd();
            free(cwd);
        }
        // cwd should be our starting directory
        char *cwd = getcwd(NULL, PATH_MAX);
        TEST_ASSERT(strcmp(cwd_workspace, cwd) == 0, "expected %s, got %s");
        guard_free(cwd);
    } else {
        TEST_THROW_ERROR("mkdir function failed");
    }
    TEST_RETURN
}

TEST_UNIT(is_file_compressed) {
    const char *filenames[] = {
        "zstd", "bz2", "gz", "xz", "zip",
    };
    char datadir[PATH_MAX] = {0};
    snprintf(datadir, sizeof(datadir), "%s/compression", TEST_DATA_DIR);

    char inputfile[PATH_MAX] = {0};
    for (size_t i = 0; i < sizeof(filenames) / sizeof(*filenames); i++) {
        snprintf(inputfile, sizeof(inputfile), "%s/%s", datadir, filenames[i]);
        const int compressed = is_file_compressed(inputfile);
        SYSDEBUG("[%zu] is %s compressed? => %s", i, inputfile, compressed ? "Yes" : "No");
        TEST_ASSERT(compressed == true, "compression should have been detected");
    }

    snprintf(inputfile, sizeof(inputfile), "%s/none", datadir);
    TEST_ASSERT(is_file_compressed(inputfile) == false, "'none' file should not be detected as compressed data");

    for (size_t i = 0; i < sizeof(filenames) / sizeof(*filenames); i++) {
        char bytes[128];
        if (get_random_bytes(bytes, sizeof(bytes))) {
            TEST_THROW_ERROR("get_random_bytes failed: %s, %s", bytes, strerror(errno));
        }

        FILE *fp = fopen(filenames[i], "wb");
        if (!fp) {
            TEST_THROW_ERROR("fopen failed: %s, %s", filenames[i], strerror(errno));
        }

        bytes[0] = 'J';
        const size_t bytes_written = fwrite(bytes, 1, sizeof(bytes), fp);
        if (bytes_written != sizeof(bytes)) {
            TEST_THROW_ERROR("fwrite failed: %s, %s", bytes, strerror(errno));
        }
        fclose(fp);

        TEST_ASSERT(is_file_compressed(filenames[i]) == false, "random data should not be detected as compressed");
    }
    TEST_RETURN
}


TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
            TEST_UNIT_REPR(listdir),
            TEST_UNIT_REPR(redact_sensitive),
            TEST_UNIT_REPR(fix_tox_conf),
            TEST_UNIT_REPR(xml_pretty_print_in_place),
            TEST_UNIT_REPR(path_store),
            TEST_UNIT_REPR(isempty_dir),
            TEST_UNIT_REPR(xmkstemp),
            TEST_UNIT_REPR(msg),
            TEST_UNIT_REPR(git_clone_and_describe),
            TEST_UNIT_REPR(touch),
            TEST_UNIT_REPR(find_program),
            TEST_UNIT_REPR(file_readlines),
            TEST_UNIT_REPR(path_dirname),
            TEST_UNIT_REPR(path_basename),
            TEST_UNIT_REPR(expandpath),
            TEST_UNIT_REPR(rmtree),
            TEST_UNIT_REPR(dirstack),
            TEST_UNIT_REPR(pushd_popd),
            TEST_UNIT_REPR(pushd_popd_suggested_workflow),
            TEST_UNIT_REPR(is_file_compressed),
    };

    TEST_DATA_DIR = getenv("TEST_DATA");
    if (!TEST_DATA_DIR) {
        fprintf(stderr, "TEST_DATA environment variable not set");
        exit(EXIT_FAILURE);
    }

    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}