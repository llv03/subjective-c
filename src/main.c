#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#include "codegen.h"
#include "common.h"
#include "lexer.h"
#include "parser.h"

static void print_usage(const char *prog) {
    fprintf(stderr,
            "Usage:\n"
            "  %s compile <input.sc> [output.c]\n"
            "  %s run <input.sc>\n",
            prog,
            prog);
}

static char *derive_c_output_path(const char *input_path) {
    size_t n = strlen(input_path);
    char *out = (char *)malloc(n + 3);
    if (!out) {
        return NULL;
    }
    memcpy(out, input_path, n + 1);
    char *dot = strrchr(out, '.');
    if (dot && strcmp(dot, ".sc") == 0) {
        strcpy(dot, ".c");
        return out;
    }
    strcat(out, ".c");
    return out;
}

static int compile_sc_to_c(const char *input_sc, const char *output_c) {
    char *src = read_file_all(input_sc);
    if (!src) {
        fprintf(stderr, "Failed to read input: %s\n", input_sc);
        return 1;
    }

    TokenVec toks = lex_source(src);
    Program program = {0};
    if (!parse_tokens(toks, input_sc, &program)) {
        fprintf(stderr, "Compilation failed due to errors.\n");
        return 1;
    }

    emit_program(&program, output_c);
    printf("Generated %s from %s\n", output_c, input_sc);
    return 0;
}

static int wait_child_or_fail(pid_t pid, const char *label) {
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) {
        fprintf(stderr, "Failed waiting for %s: %s\n", label, strerror(errno));
        return 1;
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return 1;
    }
    return 0;
}

static int run_command(char *const argvv[], const char *label) {
    pid_t pid = fork();
    if (pid < 0) {
        fprintf(stderr, "Failed to fork for %s: %s\n", label, strerror(errno));
        return 1;
    }
    if (pid == 0) {
        execvp(argvv[0], argvv);
        fprintf(stderr, "Failed to exec %s: %s\n", argvv[0], strerror(errno));
        _exit(127);
    }
    return wait_child_or_fail(pid, label);
}

static int compile_c_to_bin(const char *c_path, const char *bin_path) {
    const char *cc_env = getenv("CC");
    const char *cc = (cc_env && cc_env[0]) ? cc_env : "clang";

    char *args[] = {
        (char *)cc,
        "-std=c11",
        "-O2",
        (char *)c_path,
        "-lm",
        "-o",
        (char *)bin_path,
        NULL
    };

    if (run_command(args, "C compilation") == 0) {
        return 0;
    }

    if (cc_env && cc_env[0]) {
        fprintf(stderr, "C compilation failed using CC=%s\n", cc_env);
        return 1;
    }

    char *fallback[] = {
        "gcc",
        "-std=c11",
        "-O2",
        (char *)c_path,
        "-lm",
        "-o",
        (char *)bin_path,
        NULL
    };
    return run_command(fallback, "C compilation (gcc fallback)");
}

static int run_sc_program(const char *input_sc) {
    char c_template[] = "/tmp/subjectivec-src-XXXXXX.c";
    int c_fd = mkstemps(c_template, 2);
    if (c_fd < 0) {
        fprintf(stderr, "Failed to create temporary C file: %s\n", strerror(errno));
        return 1;
    }
    close(c_fd);

    char bin_template[] = "/tmp/subjectivec-bin-XXXXXX";
    int b_fd = mkstemp(bin_template);
    if (b_fd < 0) {
        fprintf(stderr, "Failed to create temporary binary path: %s\n", strerror(errno));
        unlink(c_template);
        return 1;
    }
    close(b_fd);
    unlink(bin_template);

    int rc = compile_sc_to_c(input_sc, c_template);
    if (rc != 0) {
        unlink(c_template);
        return rc;
    }

    rc = compile_c_to_bin(c_template, bin_template);
    if (rc != 0) {
        unlink(c_template);
        unlink(bin_template);
        return rc;
    }

    char *run_args[] = {(char *)bin_template, NULL};
    rc = run_command(run_args, "generated executable");

    unlink(c_template);
    unlink(bin_template);
    return rc;
}

int main(int argc, char **argv) {
    if (argc < 3) {
        print_usage(argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "compile") == 0) {
        const char *input = argv[2];
        char *derived = NULL;
        const char *output = NULL;
        if (argc >= 4) {
            output = argv[3];
        } else {
            derived = derive_c_output_path(input);
            if (!derived) {
                fprintf(stderr, "Out of memory\n");
                return 1;
            }
            output = derived;
        }
        int rc = compile_sc_to_c(input, output);
        free(derived);
        return rc;
    }

    if (strcmp(argv[1], "run") == 0) {
        return run_sc_program(argv[2]);
    }

    print_usage(argv[0]);
    return 1;
}
