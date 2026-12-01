#define UTILS_IMPLEMENTATION
#include "src/utils.h"

int main(int argc, char **argv) {
    Cmd cmd = { 0 };

    if (is_older_file("build", "build.c")) {
        cmd_append(&cmd, "cc");
        cmd_append(&cmd, "-o", "build");
        cmd_append(&cmd, "build.c");
        cmd_append(&cmd, "-Wall");
        cmd_append(&cmd, "-Wextra");
        if (cmd_run(&cmd) != 0) return 1;
        execvp(argv[0], argv);
    }

    if (argc == 2 && (strcmp(argv[1], "--format") == 0)) {
        cmd_append(&cmd, "indent");
        cmd_append(&cmd, "-kr");
        cmd_append(&cmd, "-nut");
        cmd_append(&cmd, "-brf");
        cmd_append(&cmd, "src/main.c", "src/utils.h");
        if (cmd_run(&cmd) != 0) return 1;
        
        remove("src/main.c~");
        remove("src/utils.h~");

        return 0;
    }

    cmd_append(&cmd, "cc");
    cmd_append(&cmd, "-o", "main");
    cmd_append(&cmd, "src/main.c");
    cmd_append(&cmd, "-I./raylib-6.2_linux_amd64/include/");
    cmd_append(&cmd, "-L./raylib-6.2_linux_amd64/lib/");
    cmd_append(&cmd, "-l:libraylib.a");
    cmd_append(&cmd, "-lX11");
    cmd_append(&cmd, "-lm");
    cmd_append(&cmd, "-Wall");
    cmd_append(&cmd, "-Wextra");
    cmd_append(&cmd, "-O3");
    if (cmd_run(&cmd) != 0) return 1;

    return 0;
}
