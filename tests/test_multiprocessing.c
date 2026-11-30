#include "testing.h"
#include "multiprocessing.h"
#include <pthread.h>

static struct MultiProcessingPool *pool;
char *commands[] = {
        "sleep 1; true",
        "sleep 2; uname -a",
        "sleep 3; /bin/echo hello world",
        "sleep 4; true",
        "sleep 5; uname -a",
        "sleep 6; /bin/echo hello world",
};

TEST_UNIT(mp_pool_init) {
    TEST_ASSERT((pool = mp_pool_init(NULL, "mplogs")) == NULL, "Pool should not be initialized with invalid ident");
    TEST_ASSERT((pool = mp_pool_init("mypool", NULL)) == NULL, "Pool should not be initialized with invalid logname");
    TEST_ASSERT((pool = mp_pool_init(NULL, NULL)) == NULL, "Pool should not be initialized with invalid arguments");
    pool = NULL;
    TEST_ASSERT((pool = mp_pool_init("mypool", "mplogs")) != NULL, "Pool initialization failed");
    if (!pool) {
        TEST_THROW_ERROR("Should not be NULL");
    }
    TEST_ASSERT(pool->num_alloc == MP_POOL_TASK_MAX, "Wrong number of default records");
    TEST_ASSERT(pool->num_used == 0, "Wrong number of used records");
    TEST_ASSERT(strcmp(pool->log_root, "mplogs") == 0, "Wrong log root directory");
    TEST_ASSERT(strcmp(pool->ident, "mypool") == 0, "Wrong identity");

    int data_bad_total = 0;
    for (size_t i = 0; i < pool->num_alloc; i++) {
        int data_bad = 0;
        struct MultiProcessingTask *task = &pool->task[i];

        data_bad += task->status == 0 ? 0 : 1;
        data_bad += task->pid == 0 ? 0 : 1;
        data_bad += task->parent_pid == 0 ? 0 : 1;
        data_bad += task->signaled_by == 0 ? 0 : 1;
        data_bad += task->time_data.t_start.tv_nsec == 0 ? 0 : 1;
        data_bad += task->time_data.t_start.tv_sec == 0 ? 0 : 1;
        data_bad += task->time_data.t_stop.tv_nsec == 0 ? 0 : 1;
        data_bad += task->time_data.t_stop.tv_sec == 0 ? 0 : 1;
        data_bad += (int) strlen(task->ident) == 0 ? 0 : 1;
        data_bad += (int) strlen(task->parent_script) == 0 ? 0 : 1;
        if (data_bad) {
            SYSERROR("%s.task[%zu] has garbage values!", pool->ident, i);
            SYSERROR("  ident: %s", task->ident);
            SYSERROR("  status: %d", task->status);
            SYSERROR("  pid: %d", task->pid);
            SYSERROR("  parent_pid: %d", task->parent_pid);
            SYSERROR("  signaled_by: %d", task->signaled_by);
            SYSERROR("  t_start.tv_nsec: %ld", task->time_data.t_start.tv_nsec);
            SYSERROR("  t_start.tv_sec: %ld", task->time_data.t_start.tv_sec);
            SYSERROR("  t_stop.tv_nsec: %ld", task->time_data.t_stop.tv_nsec);
            SYSERROR("  t_stop.tv_sec: %ld", task->time_data.t_stop.tv_sec);
            data_bad_total++;
        }
    }
    TEST_ASSERT(data_bad_total == 0, "Task array is not pristine");
    mp_pool_free(&pool);
    TEST_RETURN
}

TEST_UNIT(mp_task) {
    pool = mp_pool_init("mypool", "mplogs");

    if (pool) {
        pool->status_interval = 3;
        for (size_t i = 0; i < sizeof(commands) / sizeof(*commands); i++) {
            struct MultiProcessingTask *task;
            char task_name[100] = {0};
            snprintf(task_name, sizeof(task_name), "mytask%zu", i);
            if (!((task = mp_pool_task(pool, task_name, NULL, commands[i])))) {
                TEST_THROW_ERROR("Task should not be NULL");
            }
            TEST_ASSERT(task->pid == 0, "PID should't be non-zero at this point");
            TEST_ASSERT(task->parent_pid == 0, "Parent PID shouldn't be non-zero at this point");
            TEST_ASSERT(task->done == 0, "Cannot be done yet");
            TEST_ASSERT(task->status == -1, "Status should be -1 (not started yet)");
            TEST_ASSERT(strcmp(task->ident, task_name) == 0, "Wrong task identity");
            TEST_ASSERT(strstr(task->log_file, pool->log_root) != NULL, "Log file path must be in log_root");
        }
    }
    TEST_RETURN
}

TEST_UNIT(mp_pool_join) {
    TEST_ASSERT(mp_pool_join(pool, get_cpu_count(), 0) == 0, "Pool tasks should have not have failed");
    for (size_t i = 0; i < pool->num_used; i++) {
        struct MultiProcessingTask *task = &pool->task[i];
        TEST_ASSERT(task->done, "Task should be marked as unused");
        TEST_ASSERT(task->status == 0, "Task status should be zero (success)");
    }
    TEST_RETURN
}

TEST_UNIT(mp_pool_free) {
    mp_pool_free(&pool);
    TEST_ASSERT(pool == NULL, "Should be NULL");
    TEST_RETURN
}

TEST_UNIT(mp_pool_workflow) {
    struct testcase {
        const char *input_cmd;
        int input_join_flags;
        int expected_result;
        int expected_status;
        int expected_signal;
    };
    struct testcase tc[] = {
        {.input_cmd = "true && kill $$", .input_join_flags = 0, .expected_result = 1, .expected_status = 0, .expected_signal = SIGTERM},
        {.input_cmd = "false || kill $$", .input_join_flags = 0, .expected_result = 1, .expected_status = 0, .expected_signal = SIGTERM},
        {.input_cmd = "true", .input_join_flags = 0,.expected_result = 0, .expected_status = 0, .expected_signal = 0},
        {.input_cmd = "false", .input_join_flags = 0, .expected_result = 1, .expected_status = 1, .expected_signal = 0},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(*tc); i++) {
        struct testcase *test = &tc[i];
        struct MultiProcessingPool *p;
        struct MultiProcessingTask *task;
        TEST_ASSERT((p = mp_pool_init("workflow", "mplogs")) != NULL, "Failed to initialize pool");
        TEST_ASSERT((task = mp_pool_task(p, "task", NULL, (char *) test->input_cmd)) != NULL, "Failed to queue task");
        TEST_ASSERT(mp_pool_join(p, get_cpu_count(), test->input_join_flags) == test->expected_result, "Unexpected result");
        TEST_ASSERT(task->status == test->expected_status, "Unexpected status");
        TEST_ASSERT(task->signaled_by == test->expected_signal, "Unexpected signal");
        TEST_ASSERT(task->done, "Unexpected state. Should be marked done.");
        mp_pool_show_summary(p);
        mp_pool_free(&p);
    }
    TEST_RETURN
}

TEST_UNIT(mp_fail_fast) {
    char *commands_ff[128] = {
        "sleep 3; true",
        "sleep 5; false",
    };

    // Pad the array with tasks. None of these should execute when
    // the "fail fast" conditions are met
    char *nopcmd = "sleep 30; true";
    for (size_t i = 2; i < sizeof(commands_ff) / sizeof(*commands_ff); i++) {
        commands_ff[i] = nopcmd;
    }

    struct MultiProcessingPool *p;
    TEST_ASSERT((p = mp_pool_init("failfast", "failfastlogs")) != NULL, "Failed to initialize pool");
    for (size_t i = 0; i < sizeof(commands_ff) / sizeof(*commands_ff); i++) {
        char *command = commands_ff[i];
        char taskname[100] = {0};
        snprintf(taskname, sizeof(taskname), "task_%03zu", i);
        TEST_ASSERT(mp_pool_task(p, taskname, NULL, (char *) command) != NULL, "Failed to queue task");
    }

    TEST_ASSERT(mp_pool_join(p, get_cpu_count(), MP_POOL_FAIL_FAST) < 0, "Unexpected result");

    struct result {
        int total_signaled;
        int total_status_fail;
        int total_status_success;
        int total_unused;
    } result = {
        .total_signaled = 0,
        .total_status_fail = 0,
        .total_status_success = 0,
        .total_unused = 0,
    };
    for (size_t i = 0; i < p->num_used; i++) {
        struct MultiProcessingTask *task = &p->task[i];
        if (task->signaled_by) {
            result.total_signaled++;
        }
        if (task->status > 0) {
            result.total_status_fail++;
        }
        if (task->status == 0) {
            result.total_status_success++;
        }
        if (task->done == 1 && task->done) {
            result.total_unused++;
        }
    }
    TEST_MSG(stdout, NULL, NULL, "\ntotal_status_fail = %d\ntotal_status_success = %d\ntotal_signaled = %d\ntotal_unused = %d",
            result.total_status_fail, result.total_status_success, result.total_signaled, result.total_unused);
    TEST_ASSERT(result.total_status_fail, "Should have failures");
    TEST_ASSERT(result.total_status_success, "Should have successes");
    TEST_ASSERT(result.total_signaled, "Should have signaled PIDs");
    TEST_ASSERT(result.total_unused, "Should have tasks marked done.");
    mp_pool_show_summary(p);
    mp_pool_free(&p);
    TEST_RETURN
}

TEST_UNIT(mp_timeout) {
    struct MultiProcessingPool *p = NULL;
    p = mp_pool_init("timeout", "timeoutlogs");
    p->status_interval = 1;
    struct MultiProcessingTask *task = mp_pool_task(p, "timeout", NULL, "sleep 5");
    int timeout = 3;
    task->timeout = timeout;
    mp_pool_join(p, 1, 0);
    TEST_ASSERT(fabs(task->time_data.duration) >= timeout && task->time_data.duration < (double) timeout + 1, "Timeout occurred out of desired range");
    mp_pool_show_summary(p);
    mp_pool_free(&p);
    TEST_RETURN
}

TEST_UNIT(mp_seconds_to_human_readable) {
    const struct testcase {
        int seconds;
        const char *expected;
    } tc[] = {
        {.seconds = -1, "-1s"},
        {.seconds = 0, "0s"},
        {.seconds = 10, "10s"},
        {.seconds = 20, "20s"},
        {.seconds = 30, "30s"},
        {.seconds = 60, "1m 0s"},
        {.seconds = 125, "2m 5s"},
        {.seconds = 3600, "1h 0m 0s"},
        {.seconds = 86399, "23h 59m 59s"},
        {.seconds = 86400, "24h 0m 0s"},
    };
    for (size_t i = 0; i < sizeof(tc) / sizeof(tc[0]); i++) {
        char result[255] = {0};
        seconds_to_human_readable(tc[i].seconds, result, sizeof(result));
        TEST_ASSERT(strcmp(result, tc[i].expected) == 0, "bad output... seconds=%d, expected: %s, got: %s", tc[i].seconds, tc[i].expected, result);
    }
    TEST_RETURN
}

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static void *pool_container(void *data) {
    char *commands_sc[] = {
        "sleep 10; echo done sleeping"
    };
    struct MultiProcessingPool **x = (struct MultiProcessingPool **) data;
    struct MultiProcessingPool *p = (*x);
    pthread_mutex_lock(&mutex);
    mp_pool_task(p, "stop_resume_test", NULL, commands_sc[0]);
    mp_pool_join(p, 1, 0);
    mp_pool_show_summary(p);
    mp_pool_free(&p);
    pthread_mutex_unlock(&mutex);
    return NULL;
}

TEST_UNIT(mp_stop_continue) {
    struct MultiProcessingPool *p = NULL;
    TEST_ASSERT((p = mp_pool_init("stopcontinue", "stopcontinuelogs")) != NULL, "Failed to initialize pool");
    pthread_t th;
    pthread_create(&th, NULL, pool_container, &p);
    sleep(2);
    if (p->task[0].done != true) {
        TEST_ASSERT(kill(p->task[0].pid, SIGSTOP) == 0, "SIGSTOP failed");
        sleep(2);
        TEST_ASSERT(kill(p->task[0].pid, SIGCONT) == 0, "SIGCONT failed");
    } else {
        TEST_THROW_FAIL("Task was marked as unused when it shouldn't have been");
    }
    pthread_join(th, NULL);
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    const unit_test tests[] = {
        TEST_UNIT_REPR(mp_pool_init),
        TEST_UNIT_REPR(mp_task),
        TEST_UNIT_REPR(mp_pool_join),
        TEST_UNIT_REPR(mp_pool_free),
        TEST_UNIT_REPR(mp_pool_workflow),
        TEST_UNIT_REPR(mp_fail_fast),
        TEST_UNIT_REPR(mp_timeout),
        TEST_UNIT_REPR(mp_seconds_to_human_readable),
        TEST_UNIT_REPR(mp_stop_continue),
    };

    globals.task_timeout = 60;

    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}
