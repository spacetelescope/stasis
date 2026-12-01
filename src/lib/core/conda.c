//
// Created by jhunk on 5/14/23.
//

#include "conda.h"
#include "version_compare.h"

int micromamba_install(const struct MicromambaInfo *info) {
    if (access(info->micromamba_prefix, F_OK) == 0) {
        SYSINFO("micromamba already installed: %s", info->micromamba_prefix);
        return 0;
    }
    struct utsname sys;
    uname(&sys);

    tolower_s(sys.sysname);
    if (!strcmp(sys.sysname, "darwin")) {
        safe_strncpy(sys.sysname, "osx", sizeof(sys.sysname));
    }

    if (!strcmp(sys.machine, "x86_64")) {
        safe_strncpy(sys.machine, "64", sizeof(sys.machine));
    }

    if (!info->download_dir || isempty(info->download_dir)) {
        SYSERROR("micromamba inf->download_dir is NULL, or empty");
        return -1;
    }

    if (mkdirs(info->download_dir, 0755) < 0) {
        SYSERROR("Unable to create info->download_dir: %s", info->download_dir);
        return -1;
    }

    // If we ever want an exact version instead of "latest", we need to use this format instead:
    // https://github.com/mamba-org/micromamba-releases/releases/download/${version}/micromamba-${arch}

    // Micromamba hosts binaries on github and on their own website. Prefer github.
    // The "latest" binary from micromamba's site is compressed with bzip2 (06/2026)
    const char *url_fmts[] = {
        info->download_url,
        "https://github.com/mamba-org/micromamba-releases/releases/latest/download/micromamba-%s-%s.tar.bz2",
        "https://micro.mamba.pm/api/micromamba/%s-%s/latest",
    };
    const size_t url_fmts_max = sizeof(url_fmts) / sizeof(url_fmts[0]);

    char url[PATH_MAX] = {0};
    char installer_path[PATH_MAX] = {0};
    const char *installer_name = "mm_latest";

    size_t fail_count = 0;
    for (size_t url_i = 0; url_i < url_fmts_max; url_i++) {
        if (url_i == 0 && info->download_url) {
            // If the caller supplies a download_url, use it
            snprintf(url, sizeof(url), "%s", info->download_url);
        } else if (url_i == 0 && isempty(info->download_url)) {
            // No download_url has been defined, or is an empty string
            continue;
        } else {
            snprintf(url, sizeof(url), url_fmts[url_i], sys.sysname, sys.machine);
        }

        snprintf(installer_path, sizeof(installer_path), "%s/%s", info->download_dir, installer_name);

        if (access(installer_path, F_OK)) {
            char *errmsg = NULL;
            const long http_code = download(url, installer_path, &errmsg);
            if (HTTP_ERROR(http_code)) {
                SYSERROR("download failed: %ld: %s", http_code, errmsg);
                guard_free(errmsg);
                remove(installer_path);
                fail_count++;
                continue;
            }
            break;
        }
    }

    if (fail_count >= url_fmts_max) {
        SYSERROR("all download attempts failed");
        return -1;
    }

    char mmbin[PATH_MAX];
    snprintf(mmbin, sizeof(mmbin), "%s/micromamba", info->micromamba_prefix);

    if (access(mmbin, F_OK)) {
        mkdirs(info->micromamba_prefix, 0755);

        if (is_file_compressed(installer_path)) {
            char untarcmd[PATH_MAX * 2] = {0};
            snprintf(untarcmd, sizeof(untarcmd),
                "tar -xvf %s -C %s --strip-components=1 bin/micromamba 1>/dev/null",
                installer_path, info->micromamba_prefix);
            int untarcmd_status = system(untarcmd);
            if (untarcmd_status) {
                return -1;
            }
        } else {
            if (copy2(installer_path, mmbin, CT_PERM)) {
                SYSERROR("unable to copy %s to %s", installer_path, mmbin);
                return -1;
            }
            if (chmod(mmbin, 0755)) {
                SYSERROR("unable to set permissions: %s (%s)", mmbin, strerror(errno));
                return -1;
            }
        }
    }
    return 0;
}

int micromamba(const struct MicromambaInfo *info, char *command, ...) {
    char mmbin[PATH_MAX] = {0};
    snprintf(mmbin, sizeof(mmbin), "%s/micromamba", info->micromamba_prefix);
    if (access(mmbin, F_OK) < 0) {
        SYSERROR("Unable to run micromamba. Not installed?");
        return -1;
    }

    char cmd[STASIS_BUFSIZ] = {0};
    va_list args;
    int cmd_len = snprintf(cmd, sizeof(cmd), "%s -r %s -p %s ", mmbin, info->conda_prefix, info->conda_prefix);
    if (cmd_len < 0) {
        SYSERROR("Unable to build argument list for micromamba");
        va_end(args);
        return -1;
    }
    if ((size_t) cmd_len > sizeof(cmd)) {
        SYSERROR("micromamba command truncated");
        va_end(args);
        return -1;
    }

    va_start(args, command);
    cmd_len = vsnprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), command, args);
    if (cmd_len < 0) {
        SYSERROR("Unable to append arguments to micromamba command");
        va_end(args);
        return -1;
    }
    if ((size_t) cmd_len > sizeof(cmd)) {
        SYSERROR("micromamba command truncated while appending arguments");
        va_end(args);
        return -1;
    }
    va_end(args);

    mkdirs(info->conda_prefix, 0755);

    char rcpath[PATH_MAX];
    snprintf(rcpath, sizeof(rcpath), "%s/.condarc", info->conda_prefix);
    touch(rcpath);
    if (errno == ENOENT) {
        errno = 0;
    }

    setenv("CONDARC", rcpath, 1);
    setenv("MAMBARC", rcpath, 1);
    setenv("MAMBA_ROOT_PREFIX", info->conda_prefix, 1);
    int status = system(cmd);
    unsetenv("MAMBA_ROOT_PREFIX");

    return status;
}

int python_exec(const char *args) {
    const char *command_base = "python ";

    char *command = NULL;
    if (asprintf(&command, "%s%s", command_base, args) < 0 || !command) {
        SYSERROR("Unable to allocate command string");
        return -1;
    }
    msg(STASIS_MSG_L3, "Executing: %s\n", command);

    const int result = system(command);
    guard_free(command);
    return result;
}

int pip_exec(const char *args) {
    const char *command_base = "python -m pip ";

    char *command = NULL;
    if (asprintf(&command, "%s%s", command_base, args) < 0 || !command) {
        SYSERROR("Unable to allocate command string");
        return -1;
    }
    msg(STASIS_MSG_L3, "Executing: %s\n", command);

    const int result = system(command);
    guard_free(command);
    return result;
}

char *python_importlib_metadata_version(const char *package_name) {
    int status = 0;
    char cmd[PATH_MAX] = {0};

    if (strpbrk(package_name, "\\/*{}()|;&\"'\r\n")) {
        SYSERROR("package name is invalid: '%s'", package_name);
        return NULL;
    }
    snprintf(cmd, sizeof(cmd), "python3 -c 'from importlib.metadata import version; print(version(r\x22%s\x22))'", package_name);

    char *version = shell_output(cmd, &status);
    if (status) {
        SYSERROR("version detection failed");
        guard_free(version);
        return NULL;
    }
    if (!version) {
        SYSERROR("unable to allocate version");
        return NULL;
    }
    strip(version);
    return version;
}


static const char *PKG_ERROR_STR[] = {
    "success",
    "[internal] unhandled package manager mode",
    "[internal] unable to create temporary log for process output",
    "package manager encountered an error at runtime",
    "package manager received a signal",
    "package manager failed to execute",
};

const char *pkg_index_provides_strerror(int code) {
    code = -code - (-PKG_INDEX_PROVIDES_ERROR_MESSAGE_OFFSET);
    return PKG_ERROR_STR[code];
}

int pkg_index_provides(int mode, const char *index, const char *spec, const char *logdir) {
    char cmd[PATH_MAX] = {0};
    char spec_local[255] = {0};

    if (isempty((char *) spec)) {
        // NULL or zero-length; no package spec means there's nothing to do.
        return PKG_NOT_FOUND;
    }

    // Normalize the local spec string
    safe_strncpy(spec_local, spec, sizeof(spec_local));
    tolower_s(spec_local);
    lstrip(spec_local);
    strip(spec_local);

    if (mkdirs(logdir, 0700) < 0) {
        SYSERROR("Unable to create log directory: %s", logdir ? logdir : "NULL");
        return -1;
    }

    const int stdout_stream = 0;
    const int stderr_stream = 1;
    const int stdout_st = 0;
    //const int stderr_st = 1;
    char logfile[2][PATH_MAX] = {0};
    int logfile_fd[2] = {-1, -1};
    struct stat logfile_st[2] = {0};

    for (size_t i = 0; i < sizeof(logfile) / sizeof(logfile[0]); i++) {
        const char logfile_template[] = "STASIS-package_exists.XXXXXX";
        snprintf(logfile[i], sizeof(logfile[i]), "%s/%s", logdir, logfile_template);
        logfile_fd[i] = mkstemp(logfile[i]);
        if (logfile_fd[i] < 0) {
            SYSERROR("unable to create log file: %s", logfile[i]);
            remove(logfile[i]);  // fail harmlessly if not present
            return PKG_INDEX_PROVIDES_E_INTERNAL_LOG_HANDLE;
        }
    }

    int status = 0;
    struct Process proc = {0};
    snprintf(proc.f_stdout, sizeof(proc.f_stdout), "%s", logfile[stdout_stream]);
    snprintf(proc.f_stderr, sizeof(proc.f_stderr), "%s", logfile[stderr_stream]);

    if (mode == PKG_USE_PIP) {
        // Do an installation in dry-run mode to see if the package exists in the given index.
        // The --force argument ignores local installation and cache, and actually polls the remote index(es)
        safe_strncpy(cmd, "python -m pip install --force --dry-run --no-cache --no-deps ", sizeof(cmd));
        if (index) {
            snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), "--index-url='%s' ", index);
        }
        snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), "'%s' ", spec_local);
    } else if (mode == PKG_USE_CONDA) {
        safe_strncpy(cmd, "mamba search ", sizeof(cmd));

        if (index) {
            snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), "--channel '%s' ", index);
        }
        snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), "'%s' ", spec_local);
    } else {
        return PKG_INDEX_PROVIDES_E_INTERNAL_MODE_UNKNOWN;
    }

    // Print errors only when shell() itself throws one
    // If some day we want to see the errors thrown by pip too, use this
    // condition instead:  (status != 0)
    SYSDEBUG("Executing: %s", cmd);
    status = shell(&proc, cmd);

    // Populate stat data for log files
    for (size_t i = 0; i < sizeof(logfile) / sizeof(logfile[0]); i++) {
        if (stat(logfile[i], &logfile_st[i])) {
            SYSERROR("Unable to stat %s", logfile[i]);
            return -1;
        }
    }

    if (WTERMSIG(proc.returncode)) {
        // This gets its own return value because if the external program
        // received a signal, even its status is zero, it's not reliable
        return PKG_INDEX_PROVIDES_E_MANAGER_SIGNALED;
    }

    int final = PKG_FOUND;
    if (status < 0) {
        final = PKG_INDEX_PROVIDES_E_MANAGER_EXEC;
    } else if (WEXITSTATUS(proc.returncode) > 1) {
        // Pip and conda both return 2 on argument parsing errors
        final = PKG_INDEX_PROVIDES_E_MANAGER_RUNTIME;
    } else if (logfile_st[stdout_st].st_size > 1 && WEXITSTATUS(proc.returncode) == 0) {
        // modern mamba return zero when a package not found.
        // even more ridiculous; the error messages are written to stdout, not stderr
        struct StrList *output = strlist_init();
        if (!output) {
            SYSERROR("unable to allocate memory for stdout log list");
            return -1;
        }
        if (strlist_append_file(output, logfile[stdout_stream], NULL)) {
            strlist_free(&output);
            SYSERROR("unable to append stdout log to list: %s", logfile[stdout_stream]);
            return -1;
        }
        if (strlist_contains(output, "No entries", NULL)) {
            final = PKG_NOT_FOUND;
        }
        strlist_free(&output);
    } else if (WEXITSTATUS(proc.returncode) == 1) {
        // Pip and conda both return 1 when a package is not found.
        // Unfortunately this applies to botched version specs, too.
        final = PKG_NOT_FOUND;
    }

    if (final != PKG_FOUND && final != PKG_NOT_FOUND) {
        SYSERROR("Command exited non-zero (%d)", status);
        for (size_t i = 0; i < sizeof(logfile) / sizeof(logfile[0]); i++) {
            const char *stream_name = i == 0 ? "stdout" : "stderr";
            if (!logfile_st[i].st_size) {
                continue;
            }
            SYSDEBUG("(%s): %s", stream_name, logfile[i]);
            FILE *fp = fdopen(logfile_fd[i], "r");
            if (!fp) {
                remove(logfile[i]);
                return -1;
            }

            fflush(stdout);
            fflush(stderr);

            char line[STASIS_BUFSIZ] = {0};
            while (fgets(line, sizeof(line) - 1, fp) != NULL) {
                SYSINFO("(%s): %s", stream_name, strip(line));
            }

            fflush(stderr);
            fclose(fp);
        }
    }


    // Remove log files
    for (size_t i = 0; i < sizeof(logfile) / sizeof(logfile[0]); i++) {
        remove(logfile[stdout_stream]);
    }
    return final;
}

int conda_exec(const char *args) {
    const char *mamba_commands[] = {
            "build",
            "install",
            "update",
            "create",
            "list",
            "search",
            "run",
            "info",
            "clean",
            "activate",
            "deactivate",
            NULL
    };
    char conda_as[10] = {0};

    const char *last_mamba_command = NULL;
    safe_strncpy(conda_as, "conda", sizeof(conda_as));
    for (size_t i = 0; mamba_commands[i] != NULL; i++) {
        if (startswith(args, mamba_commands[i])) {
            last_mamba_command = mamba_commands[i];
            safe_strncpy(conda_as, "mamba", sizeof(conda_as));
            break;
        }
    }

    const int boa_present = find_program("boa") != NULL;
    if (!boa_present) {
        if (last_mamba_command && !strcmp(last_mamba_command, "build")) {
            safe_strncpy(conda_as, "conda", sizeof(conda_as));
        }
    }

    const char *command_fmt = "%s %s";
    const int len = snprintf(NULL, 0, command_fmt, conda_as, args);
    char *command = calloc(len + 1, sizeof(*command));
    if (!command) {
        return -1;
    }

    snprintf(command, len + 1, command_fmt, conda_as, args);
    msg(STASIS_MSG_L3, "Executing: %s\n", command);
    const int result = system(command);
    guard_free(command);
    return result;
}

static int conda_prepend_bin(const char *root) {
    char conda_bin[PATH_MAX] = {0};

    snprintf(conda_bin, sizeof(conda_bin), "%s/bin", root);
    if (env_manipulate_pathstr("PATH", conda_bin, PM_PREPEND | PM_ONCE)) {
        return -1;
    }
    return 0;
}

static int conda_prepend_condabin(const char *root) {
    char conda_condabin[PATH_MAX] = {0};

    snprintf(conda_condabin, sizeof(conda_condabin), "%s/condabin", root);
    if (env_manipulate_pathstr("PATH", conda_condabin, PM_PREPEND | PM_ONCE)) {
        return -1;
    }
    return 0;
}

static int env0_to_runtime(const char *logfile) {
    FILE *fp = fopen(logfile, "r");
    if (!fp) {
        SYSERROR("unable to open log file for reading: %s, %s", logfile, strerror(errno));
        return -1;
    }

    while (!feof(fp)) {
        char buf[STASIS_BUFSIZ] = {0};
        int ch = 0;
        size_t z = 0;
        // We are ingesting output from "env -0" and can't use fgets()
        // Copy each character into the buffer until we encounter '\0' or EOF
        while (z < sizeof(buf) && (ch = (int) fgetc(fp)) != 0) {
            if (ch == EOF) {
                break;
            }
            buf[z] = (char) ch;
            z++;
        }
        buf[strlen(buf)] = 0;

        if (!strlen(buf)) {
            continue;
        }

        char **part = split(buf, "=", 1);
        if (!part) {
            SYSERROR("unable to split environment variable buffer: %s", strerror(errno));
            fclose(fp);
            return -1;
        }
        if (!part[0]) {
            SYSWARN("Invalid environment variable key ignored: '%s'", buf);
        } else if (!part[1]) {
            SYSWARN("Invalid environment variable value ignored: '%s'", buf);
        } else {
            setenv(part[0], part[1], 1);
        }
        guard_array_free(part);
    }
    fclose(fp);
    return 0;
}

int conda_activate(const char *root, const char *env_name) {
    const char *init_script_conda = "/etc/profile.d/conda.sh";
    char path_conda[PATH_MAX] = {0};
    char logfile[PATH_MAX] = {0};
    struct Process proc = {0};

    // Where to find conda's init scripts
    snprintf(path_conda, sizeof(path_conda), "%s%s", root, init_script_conda);

    // Set the path to our stdout log
    // Emulate mktemp()'s behavior. Give us a unique file name, but don't use
    // the file handle at all. We'll open it as a FILE stream soon enough.
    snprintf(logfile, sizeof(logfile), "%s/%s", globals.tmpdir, "shell_XXXXXX");

    int fd = mkstemp(logfile);
    if (fd < 0) {
       SYSERROR("log file creation failed: %s, %s", logfile, strerror(errno));
       return -1;
    }
    close(fd);

    // Configure our process for output to a log file
    safe_strncpy(proc.f_stdout, logfile, sizeof(proc.f_stdout));

    // Verify conda's init scripts are available
    if (access(path_conda, F_OK) < 0) {
        SYSERROR("conda is missing: %s, %s", path_conda, strerror(errno));
        remove(logfile);
        return -1;
    }

    // Fully activate conda and record its effect on the runtime environment
    char command[PATH_MAX * 3];
    const char *conda_shlvl_str = getenv("CONDA_SHLVL");
    unsigned long conda_shlvl = 0;
    if (conda_shlvl_str) {
        conda_shlvl = strtol(conda_shlvl_str, NULL, 10);
    }

    if (conda_prepend_condabin(root)) {
        remove(logfile);
        return -1;
    }

    if (conda_prepend_bin(root)) {
        remove(logfile);
        return -1;
    }

    snprintf(command, sizeof(command),
        "set -a\n"
        "source %s\n"
        "tempfile=$(mktemp)\n"
        "chmod 600 \"${tempfile}\"\n"
        "%s/bin/mamba shell init --shell bash --dry-run 2>/dev/null\\\n"
        "| (ignore=1; \\\n"
        "    while read line; do \\\n"
        "        if [[ \"$line\" == \"#\"* ]]; then ignore=0; fi; \\\n"
        "        if (( ignore == 0 )); then echo $line; fi; \\\n"
        "    done) 1> \"${tempfile}\"\n"
        "source \"${tempfile}\"\n"
        "rm -f \"${tempfile}\"\n"
        "%s\n"
        "conda activate %s 1>&2\n"
        "env -0\n", path_conda, root, conda_shlvl ? "conda deactivate" : ":", env_name);

    int retval = shell(&proc, command);
    if (retval) {
        // it didn't work; drop out for cleanup
        remove(logfile);
        return retval;
    }

    // Parse the log file:
    // 1. Extract the environment keys and values from the sub-shell
    // 2. Apply it to STASIS's runtime environment
    if (env0_to_runtime(logfile) < 0) {
        return -1;
    }

    remove(logfile);
    return 0;
}

int conda_check_required() {
    int status = 0;
    struct StrList *result = NULL;
    char cmd[PATH_MAX] = {0};
    const char *conda_minimum_viable_tools[] = {
            "conda-build",
            NULL
    };

    // Construct a "conda list" command that searches for all required packages
    // using conda's (python's) regex matching
    safe_strncat(cmd, "conda list '", sizeof(cmd));
    for (size_t i = 0; conda_minimum_viable_tools[i] != NULL; i++) {
        safe_strncat(cmd, "^", sizeof(cmd));
        safe_strncat(cmd, conda_minimum_viable_tools[i], sizeof(cmd));
        if (conda_minimum_viable_tools[i + 1] != NULL) {
            safe_strncat(cmd, "|", sizeof(cmd));
        }
    }
    safe_strncat(cmd, "' | cut -d ' ' -f 1", sizeof(cmd));

    // Verify all required packages are installed
    char *cmd_out = shell_output(cmd, &status);
    if (cmd_out) {
        size_t found = 0;
        result = strlist_init();
        strlist_append_tokenize(result, cmd_out, "\n");
        for (size_t i = 0; i < strlist_count(result); i++) {
            char *item = strlist_item(result, i);
            if (isempty(item) || startswith(item, "#")) {
                continue;
            }

            for (size_t x = 0; conda_minimum_viable_tools[x] != NULL; x++) {
                if (!strcmp(item, conda_minimum_viable_tools[x])) {
                    found++;
                }
            }
        }
        if (found < (sizeof(conda_minimum_viable_tools) / sizeof(*conda_minimum_viable_tools)) - 1) {
            guard_free(cmd_out);
            guard_strlist_free(&result);
            return 1;
        }
        guard_free(cmd_out);
        guard_strlist_free(&result);
    } else {
        SYSERROR("The base package requirement check could not be performed");
        return 2;
    }
    return 0;
}

int conda_setup_headless(struct CondaCapabilities *cc) {
    mkdirs(cc->prefix, 0755);

    char rcpath[PATH_MAX];
    snprintf(rcpath, sizeof(rcpath), "%s/.condarc", cc->prefix);
    touch(rcpath);
    if (errno == ENOENT) {
        errno = 0;
    }

    setenv("CONDARC", rcpath, 1);
    setenv("MAMBARC", rcpath, 1);
    setenv("MAMBA_ROOT_PREFIX", cc->prefix, 1);

    if (globals.verbose) {
        conda_exec("config --system --set quiet false");
    } else {
        // Not verbose, so squelch conda's noise
        conda_exec("config --system --set quiet true");
    }

    // Configure conda for headless CI
    conda_exec("config --system --set auto_update_conda false");     // never update conda automatically
    conda_exec("config --system --set notify_outdated_conda false"); // never notify about outdated conda version
    conda_exec("config --system --set always_yes true");             // never prompt for input
    conda_exec("config --system --set safety_checks disabled");      // speedup
    conda_exec("config --system --set rollback_enabled false");      // speedup
    conda_exec("config --system --set report_errors false");         // disable data sharing
    conda_exec("config --system --set solver libmamba");             // use a real solver

    char cmd[PATH_MAX];
    size_t total = 0;
    const char *cmd_fmt = "'%s'";
    if (globals.conda_packages && strlist_count(globals.conda_packages)) {
        // Push or pop build packages based on capabilities
        size_t boa_index = 0;
        const int boa_requested = strlist_contains(globals.conda_packages, "boa", &boa_index);
        if (boa_requested && !cc->require_boa) {
            SYSWARN("Removing boa from global package list due to incompatible conda version (too new): %s", cc->conda_version);
            strlist_remove(globals.conda_packages, boa_index);
        } else if (!boa_requested && cc->require_boa) {
            SYSWARN("Adding boa to global package list");
            strlist_append(&globals.conda_packages, "boa");
        }


        memset(cmd, 0, sizeof(cmd));
        safe_strncpy(cmd, "install ", sizeof(cmd));

        total = strlist_count(globals.conda_packages);
        for (size_t i = 0; i < total; i++) {
            char *item = strlist_item(globals.conda_packages, i);
            if (isempty(item)) {
                continue;
            }

            snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), cmd_fmt, item);
            if (i < total - 1) {
                safe_strncat(cmd, " ", sizeof(cmd));
            }
        }

        if (conda_exec(cmd)) {
            SYSERROR("Unable to install user-defined base packages (conda)");
            return 1;
        }
    }

    if (globals.pip_packages && strlist_count(globals.pip_packages)) {
        memset(cmd, 0, sizeof(cmd));
        safe_strncpy(cmd, "install ", sizeof(cmd));

        total = strlist_count(globals.pip_packages);
        for (size_t i = 0; i < total; i++) {
            char *item = strlist_item(globals.pip_packages, i);
            if (isempty(item)) {
                continue;
            }
            snprintf(cmd + strlen(cmd), sizeof(cmd) - strlen(cmd), cmd_fmt, item);
            if (i < total - 1) {
                safe_strncat(cmd, " ", sizeof(cmd));
            }
        }

        if (pip_exec(cmd)) {
            SYSERROR("Unable to install user-defined base packages (pip)");
            return 1;
        }
    }

    if (conda_check_required()) {
        SYSERROR("Your STASIS configuration lacks the bare"
                 " minimum software required to build conda packages."
                 " Please fix it.");
        return 1;
    }

    if (globals.always_update_base_environment) {
        if (conda_exec("update --all")) {
            SYSERROR("conda update was unsuccessful");
            return 1;
        }
    }

    return 0;
}

int conda_env_create_from_uri(char *name, char *uri, char *python_version) {
    char *uri_fs = NULL;

    // Convert a bare system path to a file:// path
    if (!strstr(uri, "://")) {
        uri_fs = calloc(PATH_MAX, sizeof(*uri_fs));
        if (!uri_fs) {
            return -1;
        }
        snprintf(uri_fs, PATH_MAX, "%s%s", "file://", uri);
    }

    char tempfile[PATH_MAX] = {0};
    snprintf(tempfile, sizeof(tempfile), "%s/remote_XXXXXX", globals.tmpdir);

    // Touch a temporary file
    int fd = mkstemp(tempfile);
    close(fd);
    unlink(tempfile);

    // We'll create a new file with the same random bits, ending with .yml
    safe_strncat(tempfile, ".yml", sizeof(tempfile));
    char *errmsg = NULL;
    const long http_code = download(uri_fs ? uri_fs : uri, tempfile, &errmsg);
    if (HTTP_ERROR(http_code)) {
        if (errmsg) {
            SYSERROR("download failed: %ld: %s", http_code, errmsg);
            guard_free(errmsg);
        }
        guard_free(uri_fs);
        return -1;
    }
    guard_free(uri_fs);

    // Rewrite python version
    char spec[255] = {0};
    snprintf(spec, sizeof(spec), "- python=%s\n", python_version);
    file_replace_text(tempfile, "- python\n", spec, 0);

    const char *fmt = "env create -n '%s' --file='%s'";
    char *env_command = NULL;
    if (asprintf(&env_command, fmt, name, tempfile) < 0 || !env_command) {
        SYSERROR("unable to allocate environment command");
        return -1;
    }

    const int status = conda_exec(env_command);
    unlink(tempfile);
    guard_free(env_command);

    return status;
}

int conda_env_create(char *name, char *python_version, char *packages) {
    const char *fmt = "create -n %s python=%s %s";
    const int len = snprintf(NULL, 0, fmt, name, python_version, packages ? packages : "");
    char *env_command = calloc(len + 1, sizeof(*env_command));
    if (!env_command) {
        return -1;
    }

    snprintf(env_command, len + 1, fmt, name, python_version, packages ? packages : "");
    const int result = conda_exec(env_command);
    guard_free(env_command);

    return result;
}

int conda_env_remove(char *name) {
    char env_command[PATH_MAX];
    snprintf(env_command, sizeof(env_command), "env remove -n %s", name);
    return conda_exec(env_command);
}

int conda_env_export(char *name, char *output_dir, char *output_filename) {
    char env_command[PATH_MAX];
    int vr = 0;
    const char *env_format = NULL;
    char *version = shell_output("conda --version", &vr);
    if (version) {
        const size_t v_offset = strlen("conda ");
        if (version_compare(GT, version + v_offset, "25.1.0")) {
            env_format = "--format=yml";
        }
        guard_free(version);
    }

    snprintf(env_command, sizeof(env_command), "env export %s -n %s -f %s/%s.yml", env_format ? env_format : "", name, output_dir, output_filename);
    return conda_exec(env_command);
}

char *conda_get_active_environment() {
    const char *name = getenv("CONDA_DEFAULT_ENV");
    if (!name) {
        return NULL;
    }

    char *result = NULL;
    result = strdup(name);
    if (!result) {
        return NULL;
    }

    return result;
}

int conda_index(const char *path) {
    char command[PATH_MAX];
    snprintf(command, sizeof(command), "index %s", path);
    return conda_exec(command);
}

int conda_env_exists(const char *root, const char *name) {
    char path[PATH_MAX] = {0};
    snprintf(path, sizeof(path), "%s/envs/%s", root, name);
    return access(path, F_OK) == 0;
}

void conda_capable_free(struct CondaCapabilities *ccap) {
    guard_free(ccap->conda_version);
    guard_free(ccap->mamba_version);
    memset(ccap, 0, sizeof(*ccap));
}

int conda_capable(struct CondaCapabilities *ccap, const char *root) {
    struct CondaCapabilities *cc = ccap;
    memset(cc, 0, sizeof(*cc));

    if (find_program("conda")) {
        cc->available = true;
    }

    if (cc->available) {
        char *conda_version = python_importlib_metadata_version("conda");
        if (!conda_version) {
            SYSERROR("conda version detection failed");
            return -1;
        }

        char *mamba_version = python_importlib_metadata_version("libmambapy");
        if (!mamba_version) {
            SYSERROR("unable to allocate mamba_version");
            guard_free(conda_version);
            return -1;
        }

        cc->prefix = root;
        if (cc->conda_version) {
            guard_free(cc->conda_version);
        }
        cc->conda_version = strdup(conda_version);

        if (cc->mamba_version) {
            guard_free(cc->mamba_version);
        }
        cc->mamba_version = strdup(mamba_version);

        if (version_compare(GT | EQ, cc->conda_version, "25.3.0")) {
            cc->require_explicit_export_format = true;
            cc->require_boa = false;
        } else {
            cc->require_explicit_export_format = false;
            cc->require_manual_activation_shim = true;
            cc->require_boa = true;
            cc->require_libmamba_solver = true;
        }

        struct Process proc = {0};
        safe_strncpy(proc.f_stderr, "/dev/null", sizeof(proc.f_stderr));
        safe_strncpy(proc.f_stdout, "/dev/null", sizeof(proc.f_stdout));
        if (shell(&proc, "mamba install --use-local --dry-run conda")) {
            cc->missing_use_local = true;
        }

        cc->usable = true;

        guard_free(mamba_version);
        guard_free(conda_version);
    }
    return 0;
}