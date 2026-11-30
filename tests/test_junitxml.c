#include "testing.h"
#include "junitxml.h"

static const char *TEST_DATA_DIR;

TEST_UNIT(junitxml_testsuite_read) {
    struct JUNIT_Testsuite *testsuite;
    char datafile[PATH_MAX] = {0};
    snprintf(datafile, sizeof(datafile), "%s/result.xml", TEST_DATA_DIR);

    if (!((testsuite = junitxml_testsuite_read(datafile)))) {
        TEST_THROW_ERROR("failed to load testsuite data");
    }
    TEST_ASSERT(testsuite->name != NULL, "Test suite must be named");
    TEST_ASSERT(testsuite->skipped > 0, "missed skipped tests");
    TEST_ASSERT(testsuite->failures > 0, "missed failed tests");
    TEST_ASSERT(testsuite->errors == 0, "should not have errored tests");
    TEST_ASSERT(testsuite->tests > 0, "missed tests");

    for (size_t i = 0; i < testsuite->_tc_inuse; i++) {
        struct JUNIT_Testcase *testcase = testsuite->testcase[i];
        if (!testcase->name) {
            TEST_THROW_ERROR("test case should not be NULL");
        }
        TEST_ASSERT(testcase->name != NULL, "name should not be NULL");
        TEST_ASSERT(testcase->classname != NULL, "classname should not be NULL");

        switch (testcase->tc_result_state_type) {
            case JUNIT_RESULT_STATE_SKIPPED:
                TEST_ASSERT(testcase->result_state.skipped != NULL, "skipped state set, but data pointer was null");
                TEST_ASSERT(testcase->result_state.skipped->message != NULL, "data pointer set, but message pointer was null");
                break;
            case JUNIT_RESULT_STATE_FAILURE:
                TEST_ASSERT(testcase->result_state.failure != NULL, "failure state set, but data pointer was null");
                TEST_ASSERT(testcase->result_state.failure->message != NULL, "data pointer set, but message pointer was null");
                break;
            case JUNIT_RESULT_STATE_ERROR:
                TEST_ASSERT(testcase->result_state.error != NULL, "error state set, but data pointer was null");
                TEST_ASSERT(testcase->result_state.error->message != NULL, "data pointer set, but message pointer was null");
                break;
            case JUNIT_RESULT_STATE_NONE:
                TEST_ASSERT(testcase->result_state.failure == NULL, "success, but has an failure record");
                TEST_ASSERT(testcase->result_state.skipped == NULL, "success, but has a skipped record ");
                TEST_ASSERT(testcase->result_state.error == NULL, "success, but has an error record");
                break;
            default:
                SYSERROR("unknown test case result type (%d)", testcase->tc_result_state_type);
                break;
        }
    }
    junitxml_testsuite_free(&testsuite);
    TEST_RETURN
}

TEST_UNIT(junitxml_testsuite_read_error) {
    struct JUNIT_Testsuite *testsuite;
    char datafile[PATH_MAX] = {0};
    snprintf(datafile, sizeof(datafile), "%s/result_error.xml", TEST_DATA_DIR);
    if (!((testsuite = junitxml_testsuite_read(datafile)))) {
        TEST_THROW_ERROR("failed to load testsuite data");
    }

    TEST_ASSERT(testsuite->name != NULL, "test suite must be named");
    TEST_ASSERT(testsuite->skipped == 0, "should not have any skipped tests");
    TEST_ASSERT(testsuite->failures == 0, "should not have any failures, only errors");
    TEST_ASSERT(testsuite->errors > 0, "missed failed tests");
    TEST_ASSERT(testsuite->tests > 0, "missed tests");
    TEST_ASSERT(testsuite->timestamp != NULL, "Test suite must have a timestamp");

    for (size_t i = 0; i < testsuite->_tc_inuse; i++) {
        struct JUNIT_Testcase *testcase = testsuite->testcase[i];
        if (!testcase->name) {
            TEST_THROW_ERROR("test case should not be NULL");
        }
        TEST_ASSERT(testcase->name != NULL, "name should not be NULL");
        TEST_ASSERT(testcase->classname != NULL, "classname should not be NULL");

        switch (testcase->tc_result_state_type) {
            case JUNIT_RESULT_STATE_ERROR:
                TEST_ASSERT(testcase->result_state.error != NULL, "error state set, but data pointer was null");
                TEST_ASSERT(testcase->result_state.error->message != NULL, "data pointer set, but message pointer was null");
                break;
            default:
                SYSERROR("unexpected test case result type (%d)", testcase->tc_result_state_type);
                break;
        }
    }
    junitxml_testsuite_free(&testsuite);
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(junitxml_testsuite_read),
        TEST_UNIT_REPR(junitxml_testsuite_read_error),
    };
    TEST_DATA_DIR = getenv("TEST_DATA");
    if (!TEST_DATA_DIR) {
        fprintf(stderr, "TEST_DATA environment variable not set\n");
        exit(EXIT_FAILURE);
    }
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}