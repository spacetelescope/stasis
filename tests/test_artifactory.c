#include "testing.h"
#include "artifactory.h"
#include "delivery.h"

static bool not_configured = false;
static struct JFRT_Auth gauth;
static struct JFRT_Auth gnoauth;
static struct Delivery ctx;
static const char *gbuild_name = "test_stasis_jf_build_collect_env";
static const char *gbuild_num = "1";
static const char *not_configured_msg = "Not configured to test Artifactory.";

#define SKIP_IF_NOT_CONFIGURED if (not_configured) { TEST_THROW_SKIP(not_configured_msg); }

// Delete a build
// For now, I'm keeping these out of the core library.
static int jfrog_cli_rt_build_delete(struct JFRT_Auth *auth, char *build_name, char *build_num) {
    char cmd[STASIS_BUFSIZ];
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "--build \"%s/%s\"", build_name, build_num);
    return jfrog_cli(auth, "rt", "delete", cmd);
}

static int jfrog_cli_rt_delete(struct JFRT_Auth *auth, char *pattern) {
    char cmd[STASIS_BUFSIZ];
    memset(cmd, 0, sizeof(cmd));
    snprintf(cmd, sizeof(cmd), "\"%s\"", pattern);
    return jfrog_cli(auth, "rt", "delete", cmd);
}

TEST_UNIT(jfrog_cli_rt_ping) {
    SKIP_IF_NOT_CONFIGURED
    if (jfrog_cli_rt_ping(&gauth)) {
        TEST_THROW_ERROR("server ping failed");
    }
    TEST_ASSERT(jfrog_cli_rt_ping(&gnoauth) != 0, "server ping should have failed; auth context is empty.");
    TEST_RETURN
}

TEST_UNIT(jfrog_cli_rt_build_collect_publish) {
    SKIP_IF_NOT_CONFIGURED
    struct JFRT_Upload upload;
    jfrt_upload_init(&upload);

    char *filename = "empty_file.txt";
    touch(filename);
    upload.build_name = gbuild_name;
    upload.build_number = gbuild_num;
    TEST_ASSERT(jfrog_cli_rt_upload(&gauth, &upload, filename, getenv("STASIS_JF_REPO")) == 0, "jf upload failed");
    TEST_ASSERT(jfrog_cli_rt_build_collect_env(&gauth, gbuild_name, gbuild_num) == 0, "jf environment collection failed");
    TEST_ASSERT(jfrog_cli_rt_build_publish(&gauth, gbuild_name, gbuild_num) == 0, "jf publish build failed");
    TEST_ASSERT(jfrog_cli_rt_build_delete(&gauth, gbuild_name, gbuild_num) == 0, "jf delete build failed");
    TEST_RETURN
}

TEST_UNIT(jfrog_cli_rt_upload) {
    SKIP_IF_NOT_CONFIGURED
    struct JFRT_Upload upload;
    jfrt_upload_init(&upload);

    char *filename = "empty_file_upload.txt";
    touch(filename);
    TEST_ASSERT(jfrog_cli_rt_upload(&gauth, &upload, filename, getenv("STASIS_JF_REPO")) == 0, "jf upload failed");
    TEST_RETURN
}

TEST_UNIT(jfrog_cli_rt_download) {
    SKIP_IF_NOT_CONFIGURED
    struct JFRT_Download dl;
    memset(&dl, 0, sizeof(dl));

    char *filename = "empty_file_upload.txt";
    char path[PATH_MAX] = {0};
    snprintf(path, sizeof(path), "%s/%s", getenv("STASIS_JF_REPO"), filename);
    TEST_ASSERT(jfrog_cli_rt_download(&gauth, &dl, filename, ".") == 0, "jf download failed");
    TEST_ASSERT(jfrog_cli_rt_delete(&gauth, path) == 0, "jf delete test artifact failed");
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    memset(&gauth, 0, sizeof(gauth));
    memset(&gnoauth, 0, sizeof(gnoauth));
    memset(&ctx, 0, sizeof(ctx));

    char tempdir[4096] = {0};
    snprintf(tempdir, sizeof(tempdir) - 5, "%s/tmp", TEST_SUITE_WORKSPACE_DIR);

    // enable messages from the jf tool
    globals.verbose = true;

    // create a limited delivery context
    path_store(&ctx.storage.tools_dir, PATH_MAX, tempdir, "tools");
    path_store(&ctx.storage.build_dir, PATH_MAX, tempdir, "build");
    path_store(&ctx.storage.tmpdir, PATH_MAX, ".", "tmp");
    const char *sysconfdir = getenv("STASIS_SYSCONFDIR");
    if (!sysconfdir) {
        sysconfdir = STASIS_SYSCONFDIR;
    }

    char path[PATH_MAX] = {0};
    snprintf(path, sizeof(path), "%s/bin:%s", ctx.storage.tools_dir, getenv("PATH"));
    setenv("PATH", path, 1);

    // The default config contains the URL information to download jfrog-cli
    char cfg_path[PATH_MAX] = {0};
    snprintf(cfg_path, sizeof(cfg_path), "%s/stasis.ini", sysconfdir);
    ctx._stasis_ini_fp.cfg = ini_open(cfg_path);
    if (!ctx._stasis_ini_fp.cfg) {
        SYSERROR("%s: configuration is invalid", cfg_path);
        exit(STASIS_TEST_SUITE_SKIP);
    }
    delivery_init_platform(&ctx);
    populate_delivery_cfg(&ctx, INI_READ_RENDER);
    delivery_init_artifactory(&ctx);

    // Skip this suite if we're not configured to use it
    if (jfrt_auth_init(&gauth)) {
        not_configured = true;
    }
    if (jfrog_cli_rt_ping(&gauth)) {
        not_configured = true;
    }
    const unit_test tests[] = {
        TEST_UNIT_REPR(jfrog_cli_rt_ping),
        TEST_UNIT_REPR(jfrog_cli_rt_build_collect_publish),
        TEST_UNIT_REPR(jfrog_cli_rt_upload),
        TEST_UNIT_REPR(jfrog_cli_rt_download),
    };
    TEST_SUITE_RUN(tests);
    if (not_configured) {
        exit(STASIS_TEST_SUITE_SKIP);
    }
    TEST_SUITE_RETURN
}