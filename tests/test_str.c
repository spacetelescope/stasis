#include "testing.h"

TEST_UNIT(to_short_version) {
    struct testcase {
        const char *data;
        const char *expected;
    };

    const struct testcase tc[] = {
            {.data = "1.2.3", .expected = "12"},
            {.data = "py3.12", .expected = "py312"},
            {.data = "generic-1.2.3", .expected = "generic-12"},
            {.data = "nothing to do", .expected = "nothing to do"},
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *result = to_short_version(tc[i].data);
        if (!result) {
            TEST_THROW_ERROR("result should not be NULL, input was '%s'", tc[i].data);
        }
        printf("%s[%zu], result: %s, expected: %s\n", __func__, i, result, tc[i].expected);
        TEST_ASSERT(strcmp(result, tc[i].expected) == 0, "unexpected result");
        guard_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(tolower_s) {
    struct testcase {
        const char *data;
        const char *expected;
    };

    struct testcase tc[] = {
        {.data = "HELLO WORLD", .expected = "hello world"},
        {.data = "Hello World", .expected = "hello world"},
        {.data = "hello world", .expected = "hello world"},
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char input[100] = {0};
        strncpy(input, tc[i].data, sizeof(input) - 1);
        input[sizeof(input) - 1] = '\0';
        tolower_s(input);
        TEST_ASSERT(strcmp(input, tc[i].expected) == 0, "unexpected result");
    }
    TEST_RETURN
}

TEST_UNIT(isdigit_s) {
    struct testcase {
        const char *data;
        int expected;
    };

    struct testcase tc[] = {
        {.data = "", .expected = false},
        {.data = "1", .expected = true},
        {.data = "1234567890", .expected = true},
        {.data = " 1 ", .expected = false},
        {.data = "a number", .expected = false},
        {.data = "10 numbers", .expected = false},
        {.data = "10 10", .expected = false}
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        TEST_ASSERT(isdigit_s(tc[i].data) == tc[i].expected, "unexpected result");
    }
    TEST_RETURN
}

TEST_UNIT(strdup_array_and_strcmp_array) {
    struct testcase {
        const char **data;
        const char **expected;
    };
    const struct testcase tc[] = {
        {.data = (const char *[]) {"abc", "123", NULL},
         .expected = (const char *[]) {"abc", "123", NULL}},
        {.data = (const char *[]) {"I", "have", "a", "pencil", "box", NULL},
         .expected = (const char *[]) {"I", "have", "a", "pencil", "box", NULL}},
    };

    TEST_ASSERT(strdup_array(NULL) == NULL, "returned non-NULL on NULL argument");
    for (size_t outer = 0; outer < sizeof(tc) / sizeof(*tc); outer++) {
        char **result = strdup_array((char **) tc[outer].data);
        TEST_ASSERT(strcmp_array((const char **) result, tc[outer].expected) == 0, "array members were different");
        guard_array_free(result);
    }

    const struct testcase tc_bad[] = {
            {.data = (const char *[]) {"ab", "123", NULL},
                    .expected = (const char *[]) {"abc", "123", NULL}},
            {.data = (const char *[]) {"have", "a", "pencil", "box", NULL},
                    .expected = (const char *[]) {"I", "have", "a", "pencil", "box", NULL}},
    };

    TEST_ASSERT(strcmp_array(tc[0].data, NULL) > 0, "right argument is NULL, expected positive return");
    TEST_ASSERT(strcmp_array(NULL, tc[0].data) < 0, "left argument is NULL, expected negative return");
    TEST_ASSERT(strcmp_array(NULL, NULL) == 0, "left and right arguments are NULL, expected zero return");
    for (size_t outer = 0; outer < sizeof(tc_bad) / sizeof(*tc_bad); outer++) {
        char **result = strdup_array((char **) tc_bad[outer].data);
        TEST_ASSERT(strcmp_array((const char **) result, tc_bad[outer].expected) != 0, "array members were identical");
        guard_array_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(strchrdel) {
    struct testcase {
        const char *data;
        const char *input;
        const char *expected;
    };
    const struct testcase tc[] = {
            {.data ="aaaabbbbcccc", .input = "ac", .expected = "bbbb"},
            {.data = "1I 2have 3a 4pencil 5box.", .input = "1245", .expected = "I have 3a pencil box."},
            {.data = "1I 2have 3a 4pencil 5box.", .input = "12345", .expected = "I have a pencil box."},
            {.data = "\v\v\vI\t\f  ha\tve   a\t    pen\tcil     b\tox.", .input = " \f\t\v", "Ihaveapencilbox."},
    };

    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *data = strdup(tc[i].data);
        printf("data before: %s\n", data);
        debug_hexdump(data, strlen(data) + 1);
        strchrdel(data, tc[i].input);
        printf("data after: %s\n", data);
        debug_hexdump(data, strlen(data) + 1);
        TEST_ASSERT(strcmp(data, tc[i].expected) == 0, "wrong status for condition");
        guard_free(data);
    }
    TEST_RETURN
}

TEST_UNIT(endswith) {
    struct testcase {
        const char *data;
        const char *input;
        const int expected;
    };
    struct testcase tc[] = {
            {.data = "I have a pencil box.", .input = ".", .expected = true},
            {.data = "I have a pencil box.", .input = "box.", .expected = true},
            {.data = "I have a pencil box.", .input = "pencil box.", .expected = true},
            {.data = "I have a pencil box.", .input = "a pencil box.", .expected = true},
            {.data = "I have a pencil box.", .input = "have a pencil box.", .expected = true},
            {.data = "I have a pencil box.", .input = "I have a pencil box.", .expected = true},
            {.data = ".    ", .input = ".", .expected = false},
            {.data = "I have a pencil box.", .input = "pencil box", .expected = false},
            {.data = NULL, .input = "test", .expected = false},
            {.data = "I have a pencil box", .input = NULL, .expected = false},
            {.data = NULL, .input = NULL, .expected = false},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        int result = endswith(tc[i].data, tc[i].input);
        TEST_ASSERT(result == tc[i].expected, "wrong status for condition");
    }
    TEST_RETURN
}

TEST_UNIT(startswith) {
    struct testcase {
        const char *data;
        const char *input;
        const int expected;
    };
    struct testcase tc[] = {
            {.data = "I have a pencil box.", .input = "I", .expected = true},
            {.data = "I have a pencil box.", .input = "I have", .expected = true},
            {.data = "I have a pencil box.", .input = "I have a", .expected = true},
            {.data = "I have a pencil box.", .input = "I have a pencil", .expected = true},
            {.data = "I have a pencil box.", .input = "I have a pencil box", .expected = true},
            {.data = "I have a pencil box.", .input = "I have a pencil box.", .expected = true},
            {.data = "    I have a pencil box.", .input = "I have", .expected = false},
            {.data = "I have a pencil box.", .input = "pencil box", .expected = false},
            {.data = NULL, .input = "test", .expected = false},
            {.data = "I have a pencil box", .input = NULL, .expected = false},
            {.data = NULL, .input = NULL, .expected = false},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        int result = startswith(tc[i].data, tc[i].input);
        TEST_ASSERT(result == tc[i].expected, "wrong status for condition");
    }
    TEST_RETURN
}

TEST_UNIT(num_chars) {
    struct testcase {
        const char *data;
        const char input;
        const int expected;
    };
    struct testcase tc[] = {
            {.data = "         ", .input = ' ', .expected = 9},
            {.data = "1 1 1 1 1", .input = '1', .expected = 5},
            {.data = "abc\t\ndef\nabc\ndef\n", .input = 'c', .expected = 2},
            {.data = "abc\t\ndef\nabc\ndef\n", .input = '\t', .expected = 1},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        const int count = num_chars(tc[i].data, tc[i].input);
        SYSDEBUG("input[%zu] = '%s'", i, tc[i].data);
        SYSDEBUG("result[%zu:'%c'] = %d", i, tc[i].input, count);
        TEST_ASSERT(count == tc[i].expected, "incorrect number of characters detected");
    }
    TEST_RETURN
}

TEST_UNIT(split) {
    struct testcase {
            const char *data;
            const size_t max_split;
            const char *delim;
            const char **expected;
    };
    struct testcase tc[] = {
            {.data = "a/b/c/d/e", .delim = "/", .max_split = 0, .expected = (const char *[]) {"a", "b", "c", "d", "e", NULL}},
            {.data = "a/b/c/d/e", .delim = "/", .max_split = 1, .expected = (const char *[]) {"a", "b/c/d/e", NULL}},
            {.data = "a/b/c/d/e", .delim = "/", .max_split = 2, .expected = (const char *[]) {"a", "b", "c/d/e", NULL}},
            {.data = "a/b/c/d/e", .delim = "/", .max_split = 3, .expected = (const char *[]) {"a", "b", "c", "d/e", NULL}},
            {.data = "a/b/c/d/e", .delim = "/", .max_split = 4, .expected = (const char *[]) {"a", "b", "c", "d", "e", NULL}},
            {.data = "multiple words split n times", .delim = " ", .max_split = 0, .expected = (const char *[]) {"multiple", "words", "split", "n", "times", NULL}},
            {.data = "multiple words split n times", .delim = " ", .max_split = 1, .expected = (const char *[]) {"multiple", "words split n times", NULL}},
            {.data = NULL, .delim = NULL, NULL},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char **result = split((char *) tc[i].data, tc[i].delim, tc[i].max_split);
        if (tc[i].data) {
            SYSDEBUG("input[%zu] = %s", i, tc[i].data);
            for (size_t j = 0; result[j] != NULL; j++) {
                SYSDEBUG("result[%zu][%zu] = %s", i, j, result[j]);
                debug_hexdump(result[j], strlen(result[j]) + 1);
            }
        }
        TEST_ASSERT(strcmp_array((const char **) result, tc[i].expected) == 0, "Split failed");
        guard_array_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(join) {
    struct testcase {
        const char **data;
        const char *delim;
        const char *expected;
    };
    struct testcase tc[] = {
            {.data = (const char *[]) {"a", "b", "c", "d", "e", NULL}, .delim = "", .expected = "abcde"},
            {.data = (const char *[]) {"a", NULL}, .delim = "", .expected = "a"},
            {.data = (const char *[]) {"a", "word", "or", "two", NULL}, .delim = "/", .expected = "a/word/or/two"},
            {.data = NULL, .delim = NULL, .expected = ""},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *result = join((char **) tc[i].data, tc[i].delim);
        SYSDEBUG("result[%zu] = '%s'", i, result ? result : "NULL");
        debug_hexdump(result, strlen(result ? result : ""));
        TEST_ASSERT(strcmp(result ? result : "", tc[i].expected) == 0, "failed to join array");
        guard_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(join_ex) {
    struct testcase {
        const char *delim;
        const char *expected;
    };
    struct testcase tc[] = {
            {.delim = "", .expected = "abcde"},
            {.delim = "/", .expected = "a/b/c/d/e"},
            {.delim = "\n", .expected = "a\nb\nc\nd\ne"},
            {.delim = "\n\n", .expected = "a\n\nb\n\nc\n\nd\n\ne"},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *result = join_ex((char *) tc[i].delim, "a", "b", "c", "d", "e", NULL);
        SYSDEBUG("result[%zu] = '%s'\n", i, result);
        debug_hexdump(result, (int) strlen(result) + 1);
        TEST_ASSERT(strcmp(result ? result : "", tc[i].expected) == 0, "failed to join array");
        guard_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(substring_between) {
    struct testcase {
        const char *data;
        const char *delim;
        const char *expected;
    };
    struct testcase tc[] = {
            {.data = "I like {{adjective}} spaceships", .delim = "{{}}", .expected = "adjective"},
            {.data = "I like {adjective} spaceships", .delim = "{}", .expected = "adjective"},
            {.data = "one = 'two'", .delim = "''", .expected = "two"},
            {.data = "I like {adjective> spaceships", .delim = "{}", .expected = ""}, // no match
            {.data = NULL, .delim = NULL, .expected = ""}, // both arguments NULL
            {.data = "nothing!", .delim = NULL, .expected = ""}, // null delim
            {.data = "", .delim = "{}", .expected = ""}, // no match
            {.data = NULL, .delim = "nothing!", .expected = ""}, // null sptr
            {.data = "()", .delim = "(", .expected = ""}, // delim not divisible by 2
            {.data = "()", .delim = "( )", .expected = ""}, // delim not divisible by 2
            {.data = "nothing () here", .delim = "()", .expected = ""}, // nothing exists between delimiters
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *result = substring_between((char *) tc[i].data, tc[i].delim);
        SYSDEBUG("input[%zu] = '%s'", i, tc[i].data ? tc[i].data : "NULL");
        SYSDEBUG("result[%zu] = '%s'", i, result ? result : "NULL");
        debug_hexdump(result, result ? strlen(result) + 1 : 0);
        TEST_ASSERT(strcmp(result ? result : "", tc[i].expected) == 0, "unable to extract substring");
        guard_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(strdeldup) {
    struct testcase {
        char **data;
        const char **expected;
    };
    struct testcase tc[] = {
        {.data = NULL, .expected = NULL},
        {.data = (char *[]) {"a", "a", "a", "b", "b", "b", "c", "c", "c", NULL}, .expected = (const char *[]) {"a", "b", "c", NULL}},
        {.data = (char *[]) {"a", "b", "c", "a", "b", "c", "a", "b", "c", NULL}, .expected = (const char *[]) {"a", "b", "c", NULL}},
        {.data = (char *[]) {"apple", "banana", "coconut", NULL}, .expected = (const char *[]) {"apple", "banana", "coconut", NULL}},
        {.data = (char *[]) {"apple", "banana", "apple", "coconut", NULL}, .expected = (const char *[]) {"apple", "banana", "coconut", NULL}},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char **result = strdeldup(tc[i].data);
        if (tc[i].data && result) {
            char *input_str = join((char **) tc[i].data, " ");
            SYSDEBUG("input[%zu] = '%s'", i, input_str);
            guard_free(input_str);

            char *result_str = join(result, " ");
            SYSDEBUG("result[%zu] = '%s'", i, result_str);
            debug_hexdump(result_str, strlen(result_str));
            guard_free(result_str);
        }
        TEST_ASSERT(strcmp_array((const char **) result, tc[i].expected) == 0, "incorrect number of duplicates removed");
        guard_array_free(result);
    }
    TEST_RETURN
}

TEST_UNIT(strsort) {
    TEST_THROW_SKIP("not implemented");
    TEST_RETURN
}

TEST_UNIT(strstr_array) {
    TEST_THROW_SKIP("not implemented");
    TEST_RETURN
}

TEST_UNIT(lstrip) {
    struct testcase {
        const char *data;
        const char *expected;
    };
    struct testcase tc[] = {
        {.data = "I am a string.\n", .expected = "I am a string.\n"}, // left strip only
        {.data = "I am a string.\n", .expected = "I am a string.\n"},
        {.data = "\t\t\t\tI am a string.\n", .expected = "I am a string.\n"},
        {.data = "    I    am a string.\n", .expected = "I    am a string.\n"},
    };

    TEST_ASSERT(lstrip(NULL) == NULL, "incorrect return type");
    const size_t maxlen = 64;
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *buf = calloc(maxlen + 1, sizeof(*buf));
        strncpy(buf, tc[i].data, maxlen);
        char *result = lstrip(buf);
        SYSDEBUG("input[%zu] = '%s'", i, buf);
        SYSDEBUG("result[%zu] = '%s'", i, result ? result : "NULL");
        debug_hexdump(result, maxlen);
        TEST_ASSERT(strcmp(result ? result : "", tc[i].expected) == 0, "incorrect strip-from-left");
        guard_free(buf);
    }
    TEST_RETURN
}

TEST_UNIT(strip) {
    struct testcase {
        const char *data;
        const char *expected;
    };
    struct testcase tc[] = {
            {.data = "  I am a string.\n", .expected = "  I am a string."}, // right strip only
            {.data = "\tI am a string.\n\t", .expected = "\tI am a string."},
            {.data = "\t\t\t\tI am a string.\n", .expected = "\t\t\t\tI am a string."},
            {.data = "I am a string.\n\n\n\n", .expected = "I am a string."},
            {.data = "", .expected = ""},
            {.data = " ", .expected = ""},
    };

    TEST_ASSERT(strip(NULL) == NULL, "incorrect return type");
    const ssize_t maxlen = 64;
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        char *buf = calloc(maxlen + 1, sizeof(*buf));
        strncpy(buf, tc[i].data, maxlen);
        char *result = strip(buf);
        SYSDEBUG("input[%zu] = '%s'", i, buf);
        SYSDEBUG("result[%zu] = '%s'", i, result ? result : "NULL");
        debug_hexdump(result, maxlen);
        TEST_ASSERT(strcmp(result ? result : "", tc[i].expected) == 0, "incorrect strip-from-right");
        guard_free(buf);
    }
    TEST_RETURN
}

TEST_UNIT(isempty) {
    TEST_THROW_SKIP("not implemented");
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
            TEST_UNIT_REPR(to_short_version),
            TEST_UNIT_REPR(tolower_s),
            TEST_UNIT_REPR(isdigit_s),
            TEST_UNIT_REPR(strdup_array_and_strcmp_array),
            TEST_UNIT_REPR(strchrdel),
            TEST_UNIT_REPR(strdeldup),
            TEST_UNIT_REPR(lstrip),
            TEST_UNIT_REPR(strip),
            TEST_UNIT_REPR(num_chars),
            TEST_UNIT_REPR(startswith),
            TEST_UNIT_REPR(endswith),
            TEST_UNIT_REPR(split),
            TEST_UNIT_REPR(join),
            TEST_UNIT_REPR(join_ex),
            TEST_UNIT_REPR(substring_between),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}
