#include "conda.h"
#include "delivery.h"
#include "testing.h"
#include "str.h"
#include "wheel.h"

int conda_is_installed = 0;
struct Delivery ctx;
static const char *testpkg_filename = "testpkg/dist/testpkg-1.0.0-py3-none-any.whl";

static void mock_python_package() {
    const char *pyproject_toml_data = "[build-system]\n"
        "requires = [\"setuptools >= 77.0.3\"]\n"
        "build-backend = \"setuptools.build_meta\"\n"
        "\n"
        "[project]\n"
        "name = \"testpkg\"\n"
        "version = \"1.0.0\"\n"
        "authors = [{name = \"STASIS Team\", email = \"stasis@not-a-real-domain.tld\"}]\n"
        "description = \"A STASIS test package\"\n"
        "readme = \"README.md\"\n"
        "license = \"BSD-3-Clause\"\n"
        "classifiers = [\"Programming Language :: Python :: 3\"]\n"
        "\n"
        "[project.urls]\n"
        "Homepage = \"https://not-a-real-address.tld\"\n"
        "Documentation = \"https://not-a-real-address.tld/docs\"\n"
        "Repository = \"https://not-a-real-address.tld/repo.git\"\n"
        "Issues = \"https://not-a-real-address.tld/tracker\"\n"
        "Changelog = \"https://not-a-real-address.tld/changes\"\n";
    const char *readme = "# testpkg\n\nThis is a test package, for testing.\n";

    mkdir("testpkg", 0755);
    mkdir("testpkg/src", 0755);
    mkdir("testpkg/src/testpkg", 0755);
    if (touch("testpkg/src/testpkg/__init__.py")) {
        SYSERROR("unable to write __init__.py");
        exit(1);
    }
    if (touch("testpkg/README.md")) {
        SYSERROR("unable to write README.md");
        exit(1);
    }
    if (stasis_testing_write_ascii("testpkg/pyproject.toml", pyproject_toml_data)) {
        SYSERROR("unable to write pyproject.toml");
        exit(1);
    }
    if (stasis_testing_write_ascii("testpkg/README.md", readme)) {
        SYSERROR("unable to write readme");
        exit(1);
    }
    if (pip_exec("install build")) {
        SYSERROR("unable to install build tool using pip");
        exit(1);
    }
    if (python_exec("-m build -w ./testpkg")) {
        SYSERROR("unable build test package");
        exit(1);
    }
}

TEST_UNIT(wheel_package) {
    mock_python_package();

    const char *filename = testpkg_filename;
    struct Wheel *wheel = NULL;
    int state = wheel_package(&wheel, filename);
    if (!wheel) {
        TEST_THROW_ERROR("wheel is NULL");
    }
    TEST_ASSERT(state != WHEEL_PACKAGE_E_ALLOC, "Cannot fail to allocate memory for package structure");
    TEST_ASSERT(state != WHEEL_PACKAGE_E_GET, "Cannot fail to parse wheel");
    TEST_ASSERT(state != WHEEL_PACKAGE_E_GET_METADATA, "Cannot fail to read wheel metadata");
    TEST_ASSERT(state != WHEEL_PACKAGE_E_GET_RECORDS, "Cannot fail reading wheel path records");
    TEST_ASSERT(state != WHEEL_PACKAGE_E_GET_ENTRY_POINT, "Cannot fail reading wheel entry points");
    TEST_ASSERT(state == WHEEL_PACKAGE_E_SUCCESS, "Wheel file should be usable");
    TEST_ASSERT(wheel != NULL, "wheel cannot be NULL");
    TEST_ASSERT(wheel != NULL, "wheel_package failed to initialize wheel struct");
    TEST_ASSERT(wheel->record != NULL, "Record cannot be NULL");
    TEST_ASSERT(wheel->num_record > 0, "Record count cannot be zero");
    TEST_ASSERT(wheel->tag != NULL, "Package tag list cannot be NULL");
    TEST_ASSERT(wheel->generator != NULL, "Generator field cannot be NULL");
    TEST_ASSERT(wheel->top_level != NULL, "Top level directory name cannot be NULL");
    TEST_ASSERT(wheel->wheel_version != NULL, "Wheel version cannot be NULL");
    TEST_ASSERT(wheel->metadata != NULL, "Metadata cannot be NULL");
    TEST_ASSERT(wheel->metadata->name != NULL, "Metadata::name cannot be NULL");
    TEST_ASSERT(wheel->metadata->version != NULL, "Metadata::version cannot be NULL");
    TEST_ASSERT(wheel->metadata->metadata_version != NULL, "Metadata::version (of metadata) cannot be NULL");

    // Implied test against key/id getters. If wheel_show_info segfaults, that functionality is broken.
    struct WheelDisplay si_opt;
    memset(&si_opt, true, sizeof(si_opt));
    TEST_ASSERT(wheel_show_info(wheel, si_opt) == 0, "wheel_show_info should never fail. Enum(s) might be out of sync with META_*_KEYS array(s)");

    // Get data from DIST
    const struct WheelValue dist_version = wheel_get_value_by_name(wheel, WHEEL_FROM_DIST, "Wheel-Version");
    TEST_ASSERT(dist_version.type == WHEELVAL_STR, "Wheel dist version value must be a string");
    if (!dist_version.data) {
        TEST_THROW_ERROR("Wheel dist version value must not be NULL");
    }
    TEST_ASSERT(dist_version.count != 0, "Wheel value must be populated");

    // Get data from METADATA
    const struct WheelValue meta_name = wheel_get_value_by_name(wheel, WHEEL_FROM_METADATA, "Metadata-Version");
    TEST_ASSERT(meta_name.type == WHEELVAL_STR, "Wheel metadata version value must be a string");
    if (!meta_name.data) {
        TEST_THROW_ERROR("Wheel metadata version value must not be NULL");
    }
    TEST_ASSERT(meta_name.count != 0, "Wheel metadata version value must be populated");

    wheel_package_free(&wheel);
    TEST_ASSERT(wheel == NULL, "wheel struct should be NULL after free");
    TEST_RETURN
}


TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(wheel_package),
    };

    const char *mockinidata = "[meta]\n"
                              "name = mock\n"
                              "version = 1.0.0\n"
                              "rc = 1\n"
                              "mission = generic\n"
                              "python = 3.12\n"
                              "[conda]\n"
                              "installer_name = Miniforge3\n"
                              "installer_version = 26.3.2-3\n"
                              "installer_platform = {{env:STASIS_CONDA_PLATFORM}}\n"
                              "installer_arch = {{env:STASIS_CONDA_ARCH}}\n"
                              "installer_baseurl = https://github.com/conda-forge/miniforge/releases/download/26.3.2-3\n";
    stasis_testing_write_ascii("mock.ini", mockinidata);
    struct INIFILE *ini = ini_open("mock.ini");
    ctx._stasis_ini_fp.delivery = ini;
    ctx._stasis_ini_fp.delivery_path = realpath("mock.ini", NULL);

    const char *sysconfdir = getenv("STASIS_SYSCONFDIR");
    globals.sysconfdir = strdup(sysconfdir ? sysconfdir : STASIS_SYSCONFDIR);

    char stasis_root[PATH_MAX];
    getcwd(stasis_root, sizeof(stasis_root));
    snprintf(stasis_root + strlen(stasis_root), sizeof(stasis_root) - strlen(stasis_root), "/stasis");

    ctx.storage.root = strdup(stasis_root);
    char *cfgfile = join((char *[]) {globals.sysconfdir, "stasis.ini", NULL}, "/");
    if (!cfgfile) {
        SYSERROR("unable to create path to global config");
        exit(1);
    }

    ctx._stasis_ini_fp.cfg = ini_open(cfgfile);
    if (!ctx._stasis_ini_fp.cfg) {
        SYSERROR("unable to open config file, %s", cfgfile);
        exit(1);
    }
    ctx._stasis_ini_fp.cfg_path = realpath(cfgfile, NULL);
    if (!ctx._stasis_ini_fp.cfg_path) {
        SYSERROR("unable to determine absolute path of config, %s", cfgfile);
        exit(1);
    }
    guard_free(cfgfile);

    setenv("LANG", "C", 1);
    delivery_init_tpl_pool(&ctx);
    if (bootstrap_build_info(&ctx)) {
        SYSERROR("bootstrap_build_info failed");
        exit(1);
    }
    if (delivery_init(&ctx, INI_READ_RENDER)) {
        SYSERROR("delivery_init failed");
        exit(1);
    }

    char *install_url = calloc(255, sizeof(install_url));
    delivery_get_conda_installer_url(&ctx, install_url, PATH_MAX);
    delivery_get_conda_installer(&ctx, install_url);
    delivery_install_conda(ctx.conda.installer_path, ctx.storage.conda_install_prefix);
    delivery_conda_enable(&ctx);
    guard_free(install_url);

    if (conda_activate(ctx.storage.conda_install_prefix, "base")) {
        SYSERROR("conda_activate failed");
        exit(1);
    }
    if (conda_exec("install -y conda-build")) {
        SYSERROR("conda_exec failed");
        exit(1);
    }
    if (conda_env_create("testpkg", ctx.meta.python, NULL)) {
        SYSERROR("conda_env_create failed");
        exit(1);
    }
    if (conda_activate(ctx.storage.conda_install_prefix, "testpkg")) {
        SYSERROR("conda_activate failed");
        exit(1);
    }

    TEST_SUITE_RUN(tests);

    delivery_free(&ctx);
    globals_free();

    TEST_SUITE_RETURN
}