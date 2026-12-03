#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <_stdlib.h>

#define MAX_COMMANDS 128
#define MAX_FILES 128
#define BUFFER_SIZE 4096 // 4KB

typedef struct
cat_commands {
    // simple version - only two commands (-b, -n)
    long enumerate_all_lines;
    long enumerate_filled_lines;
    char **file_names;
} cat_t;

int
command_handler(char *commands[], const int n, cat_t *cat) {
    for (int i = 0; i < n; i++) {
        if (strncmp(commands[i], "-b", 2) == 0) {
            cat->enumerate_filled_lines = 1;
        } else if (strncmp(commands[i], "-n", 2) == 0) {
            cat->enumerate_all_lines = 1;
        } else {
            return 1;
        }
    }

    return 0;
}

int
validate_file_exists(const char *file) {
    const FILE *f = fopen(file, "r");

    if (f == NULL) {
        return 1;
    }

    return 0;
}

// argv can be one of those: [file name, command name, '-'] | prolly won't do the last one
// filename space filename -> concatenate
// filename command filename -> error
// commands are stackable
int
main(const int args, char *argv[]) {

    // NOTE: test heap/stack on memory consumption later
    char *commands[MAX_COMMANDS];
    char *files[MAX_FILES];

    int lastCommand = 0;
    int lastFile = 0;

    for (int i = 1; i < args; i++) {
        if (argv[i][0] != '-') {
            files[lastFile++] = argv[i];
            continue;
        }

        commands[lastCommand++] = argv[i];
    }

    cat_t cat;
    cat.enumerate_all_lines = 0;
    cat.enumerate_filled_lines = 0;

    // validate files exist if present
    if (lastFile) {
        int i = 0;

        while (i < lastFile && !validate_file_exists(files[i])) {
            i++;
        }

        if (i < lastFile) {
            perror("File doesn't exist");
            return EXIT_FAILURE;
        }

        cat.file_names = malloc(sizeof(char *) * lastFile);

        for (i = 0; i < lastFile; i++) {
            cat.file_names[i] = files[i];
        }
    }

    if (lastCommand && command_handler(commands, lastCommand, &cat)) {
        perror("Unknown command");
        free(cat.file_names);
        return EXIT_FAILURE;
    }

    char buffer[BUFFER_SIZE];

    // interactive mode (simplified)
    if (!lastFile) {
        ssize_t line_len;
        char *new_line = NULL;
        size_t line_cap = 0;

        while ((line_len = getline(&new_line, &line_cap, stdin)) > 0) {
            if (cat.enumerate_all_lines) {
                printf("     %ld  %s", cat.enumerate_all_lines++, new_line);
            } else if (cat.enumerate_filled_lines) {
                if (new_line[0] == '\n' || new_line[0] == '\0') {
                    printf("     %s", new_line);
                } else {
                    printf("     %ld  %s", cat.enumerate_filled_lines++, new_line);
                }
            } else {
                printf("%s", new_line);
            }
        }

        free(cat.file_names);
        return EXIT_SUCCESS;
    }

    int pipe_fd[2];

    if (pipe(pipe_fd) == -1) {
        perror("pipe() failed");
        return EXIT_FAILURE;
    }

    // fcntl(pipe_fd[0], F_SETSIZE, BUFFER_SIZE);

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return EXIT_FAILURE;
    }

    // child reads from the pipe
    if (pid == 0) {
        int file = 0;
        ssize_t bytes_read;

        close(pipe_fd[STDIN_FILENO]);

        while (file < lastFile) {
            int fd = open(cat.file_names[file], O_RDONLY);

            if (fd == -1) {
                perror(cat.file_names[file]);
                return EXIT_FAILURE;
            }

            while ((bytes_read = read(fd, buffer, BUFFER_SIZE)) > 0) {
                ssize_t bytes_written = 0;

                while (bytes_written < bytes_read) {
                    ssize_t n = write(pipe_fd[STDOUT_FILENO], buffer + bytes_written, bytes_read - bytes_written);

                    if (n == -1) {
                        perror("write() failed");
                        close(fd);
                        close(pipe_fd[STDOUT_FILENO]);
                        return EXIT_FAILURE;
                    }

                    bytes_written += n;
                }
            }

            if (bytes_read == -1) {
                perror("read");
                return EXIT_FAILURE;
            }

            file++;
            close(fd);
        }

        close(pipe_fd[STDOUT_FILENO]);
    } else { // parent process
        close(pipe_fd[STDOUT_FILENO]);

        ssize_t bytes_read;

        while ((bytes_read = read(pipe_fd[STDIN_FILENO], buffer, BUFFER_SIZE)) > 0) {
            ssize_t bytes_written = 0;

            while (bytes_written < bytes_read) {
                // check buffer for '/n' characters in buffer
                // if any present and flags set to positive value output count first.

                if (cat.enumerate_all_lines) {
                    char *new_line = NULL;
                    int new_line_pos = 0;

                    while ((new_line = memchr(buffer + new_line_pos, '\n', bytes_read - new_line_pos)) != NULL) {
                        char line_number[32];

                        int len = snprintf(line_number, sizeof(line_number), "%ld  ", cat.enumerate_all_lines++);

                        ssize_t n = write(STDOUT_FILENO, line_number, len);

                        if (n == -1) {
                            perror("write() failed");
                            close(pipe_fd[STDIN_FILENO]);
                            return EXIT_FAILURE;
                        }

                        n = write(STDOUT_FILENO, buffer + new_line_pos, new_line - (buffer + new_line_pos) + 1);

                        if (n == -1) {
                            perror("write() failed");
                            close(pipe_fd[STDIN_FILENO]);
                            return EXIT_FAILURE;
                        }

                        bytes_written += n + len;
                        new_line_pos = new_line - buffer + 1;
                    }
                } else {
                    ssize_t n = write(STDOUT_FILENO, buffer + bytes_written, bytes_read - bytes_written);

                    if (n == -1) {
                        perror("write() failed");
                        close(pipe_fd[STDIN_FILENO]);
                        return EXIT_FAILURE;
                    }

                    bytes_written += n;
                }
            }
        }

        if (bytes_read == -1) {
            perror("read");
        }

        close(pipe_fd[STDIN_FILENO]);

        // do not terminate before the child
        if (wait(NULL) == -1) {
            perror("wait");
            return EXIT_FAILURE;
        }
    }

    return EXIT_SUCCESS;
}

// cat something