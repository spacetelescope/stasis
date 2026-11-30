#include "testing.h"
#include "ini.h"

TEST_UNIT(ini_open_empty) {
    struct INIFILE *ini;
    ini = ini_open("/dev/null");
    TEST_ASSERT(ini->section_count == 1, "should have at least one section pre-allocated");
    TEST_ASSERT(ini->section != NULL, "default section not present");
    ini_free(&ini);
    TEST_ASSERT(ini == NULL, "ini_free did not set pointer argument to NULL");
    TEST_RETURN
}

TEST_UNIT(ini_open) {
    const char *filename = "ini_open.ini";
    const char *data = "[default]\na=1\nb=2\nc=3\n[section name]test=true\n";
    struct INIFILE *ini;
    stasis_testing_write_ascii(filename, data);
    ini = ini_open(filename);
    TEST_ASSERT(ini->section_count == 2, "should have two sections");
    TEST_ASSERT(ini->section != NULL, "sections are not allocated");
    ini_free(&ini);
    TEST_ASSERT(ini == NULL, "ini_free did not set pointer argument to NULL");
    remove(filename);
    TEST_RETURN
}

TEST_UNIT(ini_section_search) {
    const char *filename = "ini_open.ini";
    const char *data = "[default]\na=1\nb=2\nc=3\n[section name here]\ntest=true\n";
    struct INIFILE *ini;
    struct INISection *section;

    stasis_testing_write_ascii(filename, data);

    ini = ini_open(filename);
    section = ini_section_search(&ini, INI_SEARCH_BEGINS, "section");
    TEST_ASSERT(section->data_count == 1, "should have one data variable");
    TEST_ASSERT(strcmp(section->data[0]->key, "test") == 0, "should have one data variable named 'test'");
    TEST_ASSERT(strcmp(section->data[0]->value, "true") == 0, "'test' should be equal to 'true'");
    TEST_ASSERT(strcmp(section->key, "section name here") == 0, "defined section not found");
    section = ini_section_search(&ini, INI_SEARCH_SUBSTR, "name");
    TEST_ASSERT(strcmp(section->data[0]->key, "test") == 0, "should have one data variable named 'test'");
    TEST_ASSERT(strcmp(section->data[0]->value, "true") == 0, "'test' should be equal to 'true'");
    TEST_ASSERT(strcmp(section->key, "section name here") == 0, "defined section not found");
    section = ini_section_search(&ini, INI_SEARCH_EXACT, "section name here");
    TEST_ASSERT(strcmp(section->data[0]->key, "test") == 0, "should have one data variable named 'test'");
    TEST_ASSERT(strcmp(section->data[0]->value, "true") == 0, "'test' should be equal to 'true'");
    TEST_ASSERT(strcmp(section->key, "section name here") == 0, "defined section not found");

    section = ini_section_search(&ini, INI_SEARCH_BEGINS, "bogus");
    TEST_ASSERT(section == NULL, "bogus section search returned non-NULL");
    section = ini_section_search(&ini, INI_SEARCH_BEGINS, NULL);
    TEST_ASSERT(section == NULL, "NULL argument returned non-NULL");
    ini_free(&ini);
    remove(filename);
    TEST_RETURN
}

TEST_UNIT(ini_has_key) {
    const char *filename = "ini_open.ini";
    const char *data = "[default]\na=1\nb=2\nc=3\n[section name here]\ntest=true\n";
    struct INIFILE *ini;

    stasis_testing_write_ascii(filename, data);

    ini = ini_open(filename);
    TEST_ASSERT(ini_has_key(ini, "default", "a") == true, "'default:a' key should exist");
    TEST_ASSERT(ini_has_key(NULL, "default", NULL) == false, "NULL ini object should return false");
    TEST_ASSERT(ini_has_key(ini, "default", NULL) == false, "NULL key should return false");
    TEST_ASSERT(ini_has_key(ini, NULL, "a") == false, "NULL section should return false");
    TEST_ASSERT(ini_has_key(ini, "default", "noname") == false, "'default:noname' key should not exist");
    TEST_ASSERT(ini_has_key(ini, "doesnotexist", "name") == false, "'doesnotexist:name' key should not exist");
    ini_free(&ini);
    remove(filename);
    TEST_RETURN
}

TEST_UNIT(ini_setval_getval) {
    int render_mode = INI_READ_RENDER;
    const char *filename = "ini_open.ini";
    const char *data = "[default]\na=1\nb=2\nc=3\n[section name here]\ntest=true\n";
    struct INIFILE *ini;
    struct tpl_pool *tpl = tpl_init();

    stasis_testing_write_ascii(filename, data);

    ini = ini_open(filename);
    union INIVal val;
    TEST_ASSERT(ini_setval(&ini, INI_SETVAL_REPLACE, "default", "a", "changed") == 0, "failed to set value");
    TEST_ASSERT(ini_getval(ini, "default", "a", INIVAL_TYPE_STR, render_mode, &val, &tpl) == 0, "failed to get value");
    TEST_ASSERT(strcmp(val.as_char_p, "a") != 0, "unexpected value loaded from modified variable");
    TEST_ASSERT(strcmp(val.as_char_p, "changed") == 0, "unexpected value loaded from modified variable");
    guard_free(val.as_char_p);

    TEST_ASSERT(ini_setval(&ini, INI_SETVAL_APPEND, "default", "a", " twice") == 0, "failed to set value");
    TEST_ASSERT(ini_getval(ini, "default", "a", INIVAL_TYPE_STR, render_mode, &val, &tpl) == 0, "failed to get value");
    TEST_ASSERT(strcmp(val.as_char_p, "changed") != 0, "unexpected value loaded from modified variable");
    TEST_ASSERT(strcmp(val.as_char_p, "changed twice") == 0, "unexpected value loaded from modified variable");
    guard_free(val.as_char_p);
    ini_free(&ini);
    tpl_free(&tpl);
    remove(filename);
    TEST_RETURN
}

TEST_UNIT(ini_getval_wrappers) {
    int render_mode = INI_READ_RENDER;
    const char *filename = "ini_open.ini";
    const char *data = "[default]\n"
                       "char_01a=-1\n"
                       "char_01b=127\n"
                       "uchar_01a=0\n"
                       "uchar_01b=255\n"
                       "short_01a=-1\n"
                       "short_01b=1\n"
                       "ushort_01a=0\n"
                       "ushort_01b=1\n"
                       "int_01a=-1\n"
                       "int_01b=1\n"
                       "uint_01a=0\n"
                       "uint_01b=1\n"
                       "long_01a=-1\n"
                       "long_01b=1\n"
                       "ulong_01a=0\n"
                       "ulong_01b=1\n"
                       "llong_01a=-1\n"
                       "llong_01b=1\n"
                       "ullong_01a=0\n"
                       "ullong_01b=1\n"
                       "float_01a=-1.5\n"
                       "float_01b=1.5\n"
                       "double_01a=-1.5\n"
                       "double_01b=1.5\n";
    struct INIFILE *ini = NULL;
    struct tpl_pool *tpl = tpl_init();
    int err = 0;

    stasis_testing_write_ascii(filename, data);
    ini = ini_open(filename);
    if (!ini) {
        TEST_THROW_ERROR("could not open test data");
    }

    TEST_ASSERT(ini_getval_char(ini, "default", "char_01a", render_mode, &err, &tpl) == -1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: char");
    TEST_ASSERT(ini_getval_char(ini, "default", "char_01b", render_mode, &err, &tpl) == 127, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: char");

    TEST_ASSERT(ini_getval_uchar(ini, "default", "uchar_01a", render_mode, &err, &tpl) == 0, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: uchar");
    TEST_ASSERT(ini_getval_uchar(ini, "default", "uchar_01b", render_mode, &err, &tpl) == 255, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: uchar");

    TEST_ASSERT(ini_getval_short(ini, "default", "short_01a", render_mode, &err, &tpl) == -1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: short");
    TEST_ASSERT(ini_getval_short(ini, "default", "short_01b", render_mode, &err, &tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: short");

    TEST_ASSERT(ini_getval_ushort(ini, "default", "ushort_01a", render_mode, &err, &tpl) == 0, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: ushort");
    TEST_ASSERT(ini_getval_ushort(ini, "default", "ushort_01b", render_mode, &err, &tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: ushort");

    TEST_ASSERT(ini_getval_int(ini, "default", "int_01a", render_mode, &err,&tpl) == -1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: int");
    TEST_ASSERT(ini_getval_int(ini, "default", "int_01b", render_mode, &err,&tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: int");

    TEST_ASSERT(ini_getval_uint(ini, "default", "uint_01a", render_mode, &err,&tpl) == 0, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: uint");
    TEST_ASSERT(ini_getval_uint(ini, "default", "uint_01b", render_mode, &err,&tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: uint");

    TEST_ASSERT(ini_getval_long(ini, "default", "long_01a", render_mode, &err,&tpl) == -1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: long");
    TEST_ASSERT(ini_getval_long(ini, "default", "long_01b", render_mode, &err,&tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: long");

    TEST_ASSERT(ini_getval_ulong(ini, "default", "ulong_01a", render_mode, &err,&tpl) == 0, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: ulong");
    TEST_ASSERT(ini_getval_ulong(ini, "default", "ulong_01b", render_mode, &err,&tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: ulong");

    TEST_ASSERT(ini_getval_llong(ini, "default", "llong_01a", render_mode, &err, &tpl) == -1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: llong");
    TEST_ASSERT(ini_getval_llong(ini, "default", "llong_01b", render_mode, &err, &tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: llong");

    TEST_ASSERT(ini_getval_ullong(ini, "default", "ullong_01a", render_mode, &err, &tpl) == 0, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: ullong");
    TEST_ASSERT(ini_getval_ullong(ini, "default", "ullong_01b", render_mode, &err, &tpl) == 1, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: ullong");

    TEST_ASSERT(ini_getval_float(ini, "default", "float_01a", render_mode, &err, &tpl) == -1.5F, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: float");
    TEST_ASSERT(ini_getval_float(ini, "default", "float_01b", render_mode, &err, &tpl) == 1.5F, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: float");

    TEST_ASSERT(ini_getval_double(ini, "default", "double_01a", render_mode, &err, &tpl) == -1.5L, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: double");
    TEST_ASSERT(ini_getval_double(ini, "default", "double_01b", render_mode, &err, &tpl) == 1.5L, "returned unexpected value");
    TEST_ASSERT(err == 0, "failed to convert type: double");

    tpl_free(&tpl);
    ini_free(&ini);
    TEST_RETURN
}

TEST_UNIT(ini_getall) {
    const char *filename = "ini_open.ini";
    struct INIFILE *ini = NULL;
    const char *data = "[default]\nhello=world!\nthis=is a test\nx=1\ny=0\n";

    stasis_testing_write_ascii(filename, data);
    ini = ini_open(filename);
    if (!ini) {
        TEST_THROW_ERROR("failed to open ini file");
    }

    const struct INIData *d = NULL;
    while ((d = ini_getall(ini, "default")) != NULL) {
        TEST_ASSERT(d->key != NULL, "INIData key should not be NULL");
        TEST_ASSERT(d->value != NULL, "INIData key should not be NULL");
    }
    ini_free(&ini);
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(ini_open_empty),
        TEST_UNIT_REPR(ini_open),
        TEST_UNIT_REPR(ini_section_search),
        TEST_UNIT_REPR(ini_has_key),
        TEST_UNIT_REPR(ini_setval_getval),
        TEST_UNIT_REPR(ini_getval_wrappers),
        TEST_UNIT_REPR(ini_getall),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}