#include "testing.h"
#include "conda.h"
#include "delivery.h"

#define CTX_INSTALL_CONDA() \
    do { \
        char *install_url = calloc(4096, sizeof(*install_url)); \
        if (!install_url) { \
            fprintf(stderr, "unable to allocate memory for installer url\n"); \
        } \
        delivery_get_conda_installer_url(&ctx, install_url, PATH_MAX); \
        delivery_get_conda_installer(&ctx, install_url); \
        delivery_install_conda(ctx.conda.installer_path, ctx.storage.conda_install_prefix); \
        guard_free(install_url); \
    } while (0)

TEST_UNIT(micromamba) {
    char mm_prefix[PATH_MAX] = {0};
    char c_prefix[PATH_MAX] = {0};

    snprintf(mm_prefix, sizeof(mm_prefix), "%s/%s/%s", TEST_LOCAL_WORKSPACE_DIR, "tools", "micromamba");
    snprintf(c_prefix, sizeof(c_prefix), "%s/%s", mm_prefix, "conda");

    struct testcase {
        struct MicromambaInfo mminfo;
        const char *cmd;
        int result;
    };
    struct testcase tc[] = {
            {.mminfo = {.download_dir = (char *) TEST_LOCAL_WORKSPACE_DIR, .micromamba_prefix = mm_prefix, .conda_prefix = c_prefix}, .cmd = "info", .result = 0},
            {.mminfo = {.download_dir = (char *) TEST_LOCAL_WORKSPACE_DIR, .micromamba_prefix = mm_prefix, .conda_prefix = c_prefix}, .cmd = "env list", .result = 0},
            {.mminfo = {.download_dir = (char *) TEST_LOCAL_WORKSPACE_DIR, .micromamba_prefix = mm_prefix, .conda_prefix = c_prefix}, .cmd = "run python3 -V", .result = 0},
            {.mminfo = {.download_dir = (char *) TEST_LOCAL_WORKSPACE_DIR, .micromamba_prefix = mm_prefix, .conda_prefix = c_prefix}, .cmd = "no_such_option", .result = 109},
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        struct testcase *item = &tc[i];
        TEST_ASSERT(micromamba_install(&item->mminfo) == 0, "micromamba installation failed");
        int result = micromamba(&item->mminfo, (char *) item->cmd);
        if (result > 0) {
            result = result >> 8;
        }
        TEST_ASSERT(result == item->result, "unexpected exit value");
        SYSDEBUG("micromamba command: '%s' (returned: %d)", item->cmd, result);
    }
    TEST_RETURN
}

static char conda_prefix[PATH_MAX] = {0};
struct Delivery ctx;

TEST_UNIT(conda_installation) {
    if (access(ctx.storage.conda_install_prefix, F_OK)) {
        TEST_THROW_ERROR("conda was not installed correctly");
    }
    if (conda_activate(ctx.storage.conda_install_prefix, "base")) {
        TEST_THROW_ERROR("unable to activate base environment");
    }
    if (conda_exec("info")) {
        TEST_THROW_ERROR("conda was not installed correctly");
    }
    TEST_RETURN
}

TEST_UNIT(conda_activate) {
    struct testcase {
        const char *key;
        char *value;
    };
    struct testcase tc[] = {
        {.key = "CONDA_DEFAULT_ENV",  .value = "base"},
        {.key = "CONDA_SHLVL", .value = "1"},
        {.key = "_CE_CONDA", ""},
        {.key = "_CE_M", ""},
        {.key = "CONDA_PREFIX", ctx.storage.conda_install_prefix},
    };

    if (conda_activate(ctx.storage.conda_install_prefix, "base")) {
        TEST_THROW_ERROR("unable to activate base environment");
    }
    runtime_replace(&ctx.runtime.environ, __environ);
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        struct testcase *item = &tc[i];
        char *value = getenv(item->key);
        TEST_ASSERT(value != NULL, "expected key to exist, but doesn't. conda is not activated.");
        if (value) {
            TEST_ASSERT(strcmp(value, item->value) == 0, "conda variable value mismatch");
        }
    }
    TEST_RETURN
}

TEST_UNIT(conda_exec) {
    TEST_ASSERT(conda_exec("--version") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("info") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("search fitsverify") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("create -n testenv") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("install -n testenv fitsverify") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("update -n testenv fitsverify") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("list -n testenv") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("run -n testenv fitsverify") == 0, "conda is broken");
    TEST_ASSERT(conda_exec("notasubcommand --help") != 0, "conda is broken");
    TEST_RETURN
}

TEST_UNIT(python_exec) {
    const char *python_system_path = find_program("python3");
    char python_path[PATH_MAX];
    snprintf(python_path, sizeof(python_path), "%s/bin/python3", ctx.storage.conda_install_prefix);

    TEST_ASSERT(strcmp(python_path, python_system_path ? python_system_path : "/not/found") == 0, "conda is not configured correctly.");
    TEST_ASSERT(python_exec("-V") == 0, "python is broken");
    TEST_RETURN
}

TEST_UNIT(conda_setup_headless) {
    if (!strlist_contains(globals.conda_packages, "conda-build", NULL)) {
        strlist_append(&globals.conda_packages, "conda-build");
    }
    if (!strlist_contains(globals.pip_packages, "pytest", NULL)) {
        strlist_append(&globals.pip_packages, "pytest");
    }
    struct CondaCapabilities cc;
    int capable = conda_capable(&cc, ctx.storage.conda_install_prefix);
    if (capable != EXIT_SUCCESS) {
        TEST_THROW_ERROR("conda capability check function should not fail");
    }
    TEST_ASSERT(conda_setup_headless(&cc) == 0, "headless configuration failed");
    conda_capable_free(&cc);
    TEST_RETURN
}

TEST_UNIT(conda_env_create_from_uri) {
    const char *url = "https://ssb.stsci.edu/jhunk/stasis_test/test_conda_env_create_from_uri.yml";
    char *name = strdup(__func__);
    TEST_ASSERT(conda_env_create_from_uri(name, (char *) url, "3.11") == 0, "creating an environment from a remote source failed");
    free(name);
    TEST_RETURN
}

TEST_UNIT(conda_env_create_export_remove) {
    char *name = strdup(__func__);
    TEST_ASSERT(conda_env_create(name, "3", "fitsverify") == 0, "unable to create a simple environment");
    TEST_ASSERT(conda_env_export(name, ".", name) == 0, "unable to export an environment");
    TEST_ASSERT(conda_env_remove(name) == 0, "unable to remove an environment");
    free(name);
    TEST_RETURN
}

TEST_UNIT(conda_index) {
    mkdirs("channel/noarch", 0755);
    TEST_ASSERT(conda_index("channel") == 0, "cannot index a simple conda channel");
    TEST_RETURN
}

TEST_UNIT(pip_index_provides) {
    struct testcase {
        const char *pindex;
        const char *name;
        int expected;
    };
    struct testcase tc[] = {
        {.pindex = PYPI_INDEX_DEFAULT, .name = "firewatch", .expected = PKG_FOUND},
        {.pindex = PYPI_INDEX_DEFAULT, .name = "doesnotexistfirewatch", .expected = PKG_NOT_FOUND},
        {.pindex = "bad_index", .name = "firewatch", .expected = PKG_NOT_FOUND},
        {.pindex = PYPI_INDEX_DEFAULT, .name = "", .expected = PKG_NOT_FOUND},
        {.pindex = "", .name = "", .expected = PKG_NOT_FOUND},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        const struct testcase *test = &tc[i];
        const int result = pkg_index_provides(PKG_USE_PIP, test->pindex, test->name, ".");
        TEST_ASSERT(result == test->expected, "Unexpected result");
        if (PKG_INDEX_PROVIDES_FAILED(result)) {
            SYSERROR("%s", pkg_index_provides_strerror(result));
        } else if (result == PKG_NOT_FOUND) {
            SYSERROR("package not found: '%s'", test->name);
        } else {
            SYSDEBUG("package found: '%s'", test->name);
        }
    }
    TEST_RETURN
}

TEST_UNIT(conda_get_active_environment) {
    conda_activate(ctx.storage.conda_install_prefix, "base");
    char *active_env = conda_get_active_environment();
    TEST_ASSERT(strcmp(active_env, "base") == 0, "base environment not active");
    guard_free(active_env);
    TEST_RETURN
}

TEST_UNIT(conda_provides) {
    struct testcase {
        const char *name;
        int expected;
    };
    struct testcase tc[] = {
        {.name = "fitsverify", .expected = PKG_FOUND},
        {.name = "doesnotexistfitsverify", .expected = PKG_NOT_FOUND},
        {.name = "", .expected = PKG_NOT_FOUND},
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        struct testcase *test = &tc[i];
        int result = pkg_index_provides(PKG_USE_CONDA, NULL, test->name, ".");
        printf("%s returned %d, expecting %d\n", test->name, result, test->expected);
        TEST_ASSERT(result == test->expected, "Unexpected result");
    }
    TEST_RETURN
}

TEST_UNIT(delivery_gather_tool_versions) {
    int status = delivery_gather_tool_versions(&ctx);
    TEST_ASSERT(status == 0, "Failed to gather tool versions");
    TEST_ASSERT(!isempty(ctx.conda.tool_version), "conda version is empty");
    TEST_ASSERT(!isempty(ctx.conda.tool_build_version), "conda_build version is empty");
    TEST_RETURN
}

static int unit_setup(void) {
    char cwd[4096] = {0};
    if (!getcwd(cwd, sizeof(cwd))) {
        fprintf(stderr, "unable to determine current working directory\n");
        exit(1);
    }
    setenv("HOME", cwd, 1);
    return 0;
}

static int unit_teardown(void) {
    return 0;
}

TEST_SUITE(__FILE__) {
    char stasis_root[4096] = {0};
    snprintf(stasis_root, sizeof(stasis_root) - 8, "%s/stasis", TEST_SUITE_WORKSPACE_DIR);
    mkdir(stasis_root, 0755);

    char tempdir[4096] = {0};
    snprintf(tempdir, sizeof(tempdir) - 5, "%s/tmp", TEST_SUITE_WORKSPACE_DIR);
    mkdir(tempdir, 0755);
    setenv("TMPDIR", tempdir, 1);
    snprintf(conda_prefix, strlen(tempdir) + strlen("conda") + 2, "%s/conda", tempdir);

    const char *installer_version = "26.3.2-2";
    const char *mockinidata = "[meta]\n"
                              "name = mock\n"
                              "version = 1.0.0\n"
                              "rc = 1\n"
                              "mission = generic\n"
                              "python = 3.12\n"
                              "[conda]\n"
                              "installer_name = Miniforge3\n"
                              "installer_version = %s\n"
                              "installer_platform = {{env:STASIS_CONDA_PLATFORM}}\n"
                              "installer_arch = {{env:STASIS_CONDA_ARCH}}\n"
                              "installer_baseurl = https://github.com/conda-forge/miniforge/releases/download/%s\n";
    char mockinidata_final[STASIS_BUFSIZ] = {0};
    snprintf(mockinidata_final, sizeof(mockinidata_final), mockinidata, installer_version, installer_version);

    stasis_testing_write_ascii("mock.ini", mockinidata_final);
    struct INIFILE *ini = ini_open("mock.ini");
    ctx._stasis_ini_fp.delivery = ini;
    ctx._stasis_ini_fp.delivery_path = realpath("mock.ini", NULL);

    const char *sysconfdir = getenv("STASIS_SYSCONFDIR");
    globals.sysconfdir = strdup(sysconfdir ? sysconfdir : STASIS_SYSCONFDIR);
    ctx.storage.root = strdup(stasis_root);

    setenv("LANG", "C", 1);
    delivery_init_tpl_pool(&ctx);
    bootstrap_build_info(&ctx);
    delivery_init(&ctx, INI_READ_RENDER);
    CTX_INSTALL_CONDA();
    globals.pip_packages = strlist_init();
    globals.conda_packages = strlist_init();
    strlist_append(&globals.conda_packages, "conda-build");
    delivery_conda_enable(&ctx);

    const unit_test tests[] = {
        TEST_UNIT_REPR(micromamba),
        TEST_UNIT_REPR(conda_installation),
        TEST_UNIT_REPR(conda_activate),
        TEST_UNIT_REPR(conda_setup_headless),
        TEST_UNIT_REPR(conda_provides),
        TEST_UNIT_REPR(pip_index_provides),
        TEST_UNIT_REPR(conda_get_active_environment),
        TEST_UNIT_REPR(conda_exec),
        TEST_UNIT_REPR(python_exec),
        TEST_UNIT_REPR(conda_env_create_from_uri),
        TEST_UNIT_REPR(conda_env_create_export_remove),
        TEST_UNIT_REPR(conda_index),
        TEST_UNIT_REPR(delivery_gather_tool_versions),
    };

    TEST_SUITE_SET_FIXTURE_SETUP(unit_setup);
    TEST_SUITE_SET_FIXTURE_TEARDOWN(unit_teardown);
    TEST_SUITE_RUN(tests);

    delivery_free(&ctx);
    globals_free();
    memset(&ctx, 0, sizeof(ctx));

    TEST_SUITE_RETURN
}