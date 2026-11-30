#include "delivery.h"
#include "testing.h"

static struct Test *mock_test(const int ident) {
    struct Test *test = test_init();
    if (asprintf(&test->name, "test_%d", ident) < 0) {
        return NULL;
    }
    return test;
}

TEST_UNIT(tests) {
    const int initial = TEST_NUM_ALLOC_INITIAL;
    const int balloon = initial * 10;
    struct Tests *tests = tests_init(initial);
    if (!tests) {
        TEST_THROW_ERROR("tests structure allocation failed");
    }
    TEST_ASSERT(tests->num_alloc == (size_t) initial, "incorrect number of records initialized");
    TEST_ASSERT(tests->num_used == 0, "incorrect number of records used");

    for (int i = 0; i < balloon; i++) {
        struct Test *test = mock_test(i);
        if (!test) {
            TEST_THROW_ERROR("unable to allocate memory for test %d", i);
        }
        tests_add(tests, test);
    }

    size_t errors = 0;
    for (int i = 0; i < initial * 10; i++) {
        struct Test *test = tests->test[i];
        if (!test) {
            errors++;
            continue;
        }
        if (!test->name) {
            errors++;
        }
    }
    TEST_ASSERT(errors == 0, "no errors should be detected in test->name member");

    tests_free(&tests);
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(tests),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}