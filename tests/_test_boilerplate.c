#include "testing.h"

/*
static int setup(void) {

}

static int teardown(void) {

}
*/

/*
TEST_UNIT(NAME) {
    struct testcase {

    } tc[] = {
        { // ... },
    }

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        // TEST_ASSERT();
    }
    TEST_RETURN
}
*/

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(NAME),
    };
    //TEST_SUITE_SET_FIXTURE_SETUP(setup);
    //TEST_SUITE_SET_FIXTURE_TEARDOWN(teardown);
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN();
}