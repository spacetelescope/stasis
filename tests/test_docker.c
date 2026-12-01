#include "testing.h"
#include "docker.h"

struct DockerCapabilities cap_suite;

TEST_UNIT(docker_capable) {
    struct DockerCapabilities cap;
    int result = docker_capable(&cap);
    TEST_ASSERT(result == true, "docker installation unusable");
    TEST_ASSERT(cap.available, "docker is not available");
    TEST_ASSERT(cap.build != 0, "docker cannot build images");
    // no cap.podman assertion. doesn't matter if we have docker or podman
    TEST_ASSERT(cap.usable, "docker is unusable");
    TEST_RETURN
}

TEST_UNIT(docker_exec) {
    TEST_ASSERT(docker_exec("system info", 0) == 0, "unable to print docker information");
    TEST_ASSERT(docker_exec("system info", STASIS_DOCKER_QUIET) == 0, "unable to be quiet");
    TEST_RETURN
}

TEST_UNIT(docker_sanitize_tag) {
    const char *data = "  !\"#$%&'()+,-;<=>?@[\\]^_`{|}~";
    char *input = strdup(data);
    docker_sanitize_tag(input);
    int result = 0;
    for (size_t i = 0; i < strlen(data); i++) {
        if (input[i] != '-') {
            result = 1;
            break;
        }
    }
    TEST_ASSERT(result == 0, "proper tag characters were not replaced correctly");
    guard_free(input);
    TEST_RETURN
}

TEST_UNIT(docker_build_and_script_and_save) {
    TEST_ASSERT(docker_exec("pull alpine:latest", STASIS_DOCKER_QUIET) == 0, "unable to pull an image");

    mkdir("test_docker_build", 0755);
    if (!pushd("test_docker_build")) {
        const char *dockerfile_contents = "FROM alpine:latest\nRUN apk update && apk upgrade && apk add bash\nCMD [\"bash\", \"-l\"]\n";
        stasis_testing_write_ascii("Dockerfile", dockerfile_contents);
        TEST_ASSERT(docker_build(".", "-t test_docker_build", cap_suite.build) == 0, "docker build test failed");
        TEST_ASSERT(docker_script("test_docker_build", "--rm", "uname -a", 0) == 0, "simple docker container script execution failed");
        TEST_ASSERT(docker_save("test_docker_build", ".", STASIS_DOCKER_IMAGE_COMPRESSION) == 0, "saving a simple image failed");
        TEST_ASSERT(docker_exec("load < test_docker_build.tar.*", 0) == 0, "loading a simple image failed");
        docker_exec("image rm -f test_docker_build", 0);
        remove("Dockerfile");
        popd();
        remove("test_docker_build");
    } else {
        TEST_THROW_FAIL("dir change failed");
    }
    TEST_RETURN
}

TEST_UNIT(docker_validate_compression_program) {
    TEST_ASSERT(docker_validate_compression_program(STASIS_DOCKER_IMAGE_COMPRESSION) == 0, "baked-in compression program does not exist");
    TEST_RETURN
}

TEST_SUITE(__FILE__) {
    if (!docker_capable(&cap_suite)) {
        fprintf(stderr, "cannot run docker\n");
        exit(STASIS_TEST_SUITE_SKIP);
    }
    const unit_test tests[] = {
        TEST_UNIT_REPR(docker_capable),
        TEST_UNIT_REPR(docker_exec),
        TEST_UNIT_REPR(docker_build_and_script_and_save),
        TEST_UNIT_REPR(docker_sanitize_tag),
        TEST_UNIT_REPR(docker_validate_compression_program),
    };
    TEST_SUITE_RUN(tests);
    TEST_SUITE_RETURN
}