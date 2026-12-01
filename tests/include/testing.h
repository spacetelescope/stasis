#ifndef STASIS_TESTING_H
#define STASIS_TESTING_H
#include "core.h"
#include "utils.h"
#include "stcunit.h"
#define STASIS_TEST_SUITE_FATAL 1
#define STASIS_TEST_SUITE_SKIP 127

#ifndef __FILE_NAME__
#define __FILE_NAME__ __FILE__
#endif

static inline char *stasis_testing_read_ascii(const char *filename) {
    struct stat st;
    if (stat(filename, &st)) {
        perror(filename);
        return NULL;
    }

    FILE *fp;
    fp = fopen(filename, "r");
    if (!fp) {
        perror(filename);
        return NULL;
    }

    char *result = NULL;
    result = calloc(st.st_size + 1, sizeof(*result));
    if (fread(result, sizeof(*result), st.st_size, fp) < 1) {
        guard_free(result);
        perror(filename);
        fclose(fp);
        return NULL;
    }

    fclose(fp);
    return result;
}

static inline int stasis_testing_write_ascii(const char *filename, const char *data) {
    FILE *fp = fopen(filename, "w+");
    if (!fp) {
        perror(filename);
        return -1;
    }

    if (!fprintf(fp, "%s", data)) {
        perror(filename);
        fclose(fp);
        return -1;
    }

    fclose(fp);
    return 0;
}

static inline void stasis_testing_clean_up_docker() {
    char containers_dir[PATH_MAX] = {0};
    snprintf(containers_dir, sizeof(containers_dir) - 1, "%s/.local/share/containers", TEST_SUITE_WORKSPACE_DIR);

    if (access(containers_dir, F_OK) == 0) {
        char cmd[PATH_MAX] = {0};
        snprintf(cmd, sizeof(cmd) - 1, "docker run --rm -it -v %s:/data alpine sh -c '/bin/rm -r -f /data/*' &>/dev/null", containers_dir);
        // This command will "fail" due to podman's internal protection(s). However, this gets us close enough.
        system(cmd);

        // Podman seems to defer the rollback operation on-error for a short period.
        // This buys time, so we can delete it.
        sleep(1);
        sync();
        if (rmtree(containers_dir)) {
            SYSERROR("WARNING: Unable to fully remove container directory: '%s'", containers_dir);
        }
    }
}

#endif //STASIS_TESTING_H
