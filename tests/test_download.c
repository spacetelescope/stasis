#include "testing.h"
#include "download.h"

TEST_UNIT(download) {
    enum MATCH_STYLE {
        match_begins=0,
        match_contains,
    };
    struct testcase {
        const char *url;
        long http_code;
        enum MATCH_STYLE style;
        const char *data;
        const char *errmsg;
    };
    struct testcase tc[] = {
            {.url = "https://ssb.stsci.edu/jhunk/stasis_test/test_download.txt", .http_code = 200L, .data = "It works!\n", .style = match_begins, .errmsg = NULL},
            {.url = "https://ssb.stsci.edu/jhunk/stasis_test/test_download.broken", .http_code = 404L, .data = "404", .style = match_contains, .errmsg = NULL},
            {.url = "https://example.tld", .http_code = -1L, .data = NULL, .errmsg = "Couldn't resolve host name"},
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        const char *filename = "output.txt";
        char errmsg[STASIS_BUFSIZ] = {0};
        char *errmsg_p = errmsg;
        long http_code = download((char *) tc[i].url, filename, &errmsg_p);
        if (tc[i].errmsg) {
            TEST_ASSERT(strlen(errmsg_p), "an error should have been thrown by curl, but wasn't");
            fflush(stderr);
            SYSERROR("curl error message: %s", errmsg_p);
        } else {
            TEST_ASSERT(!strlen(errmsg_p), "unexpected error thrown by curl");
        }
        TEST_ASSERT(http_code == tc[i].http_code, "expecting non-error HTTP code");

        char *data = stasis_testing_read_ascii(filename);
        if (http_code >= 0) {
            TEST_ASSERT(data != NULL, "data should not be null");
            printf("FILE: %s\nLOCAL: '%s'\nREMOTE: '%s'\n", tc[i].url, data, tc[i].data);
            if (tc[i].style == match_begins) {
                TEST_ASSERT(strncmp(data, tc[i].data, strlen(tc[i].data)) == 0, "data file does not begin with the expected contents");
            } else if (tc[i].style == match_contains) {
                TEST_ASSERT(strstr(data, tc[i].data) != NULL, "data file does not contain the expected contents");
            } else {
                TEST_ASSERT(false, "Unrecognized matching mode");
            }
        } else {
            TEST_ASSERT(http_code == -1, "http_code should be -1 on fatal curl error");
            TEST_ASSERT(data == NULL, "data should be NULL on fatal curl error");
        }
        guard_free(data);
        remove(filename);
    }
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(download),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}