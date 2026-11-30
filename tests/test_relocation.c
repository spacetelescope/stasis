#include "testing.h"

static const char *test_string = "The quick brown fox jumps over the lazy dog.";
static const char *targets[] = {
        "The", "^^^ quick brown fox jumps over the lazy dog.",
        "quick", "The ^^^ brown fox jumps over the lazy dog.",
        "brown fox jumps over the", "The quick ^^^ lazy dog.",
        "lazy", "The quick brown fox jumps over the ^^^ dog.",
        "dog", "The quick brown fox jumps over the lazy ^^^.",
};

TEST_UNIT(replace_text) {
    for (size_t i = 0; i < sizeof(targets) / sizeof(*targets); i += 2) {
        const char *target = targets[i];
        const char *expected = targets[i + 1];
        char input[STASIS_BUFSIZ] = {0};
        safe_strncpy(input, test_string, sizeof(input));

        printf("input: %s\n", input);
        printf("target: %s\n", target);
        TEST_ASSERT(replace_text(input, target, "^^^", 0) == 0, "string replacement failed");
        printf("result: %s\n\n", input);
        TEST_ASSERT(strcmp(input, expected) == 0, "unexpected replacement");
    }
    TEST_RETURN
}

TEST_UNIT(file_replace_text) {
    for (size_t i = 0; i < sizeof(targets) / sizeof(*targets); i += 2) {
        const char *filename = "test_file_replace_text.txt";
        const char *target = targets[i];
        const char *expected = targets[i + 1];

        FILE *fp = fopen(filename, "w");
        if (fp) {
            fprintf(fp, "%s", test_string);
            fclose(fp);
            TEST_ASSERT(file_replace_text(filename, target, "^^^", 0) == 0, "string replacement failed");
        } else {
            TEST_THROW_ERROR("failed to open file for writing");
        }

        char input[STASIS_BUFSIZ] = {0};
        fp = fopen(filename, "r");
        if (fp) {
            fread(input, sizeof(*input), sizeof(input), fp);
            TEST_ASSERT(strcmp(input, expected) == 0, "unexpected replacement");
            fclose(fp);
        } else {
            TEST_THROW_ERROR("failed to open file for reading");
        }
    }
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(replace_text),
        TEST_UNIT_REPR(file_replace_text),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}